//! Kohaku MCP for Adobe InDesign's tool xpath (2026-12-09): XPath 3.1 asked of a document.
//!
//! The tree is kid-doctree's - another plug-in's Find: XPath tree, by the same names, so an expression written for
//! one is read the same by the other - built from what the plug-in hands over: the document index's tables
//! (KIDMCPIndex: read through the DOM and checked against it, the tables the tool sql reads) and the styles' names as
//! Find/Change writes them (style_names: the plug-in reads them through the SDK). Nothing here touches InDesign.
//!
//! WHAT THE TREE HOLDS: the spreads, their pages, the objects on them - groups and frames nested as they are, a frame's
//! picture its image element - and what stands on no page (pasteboard); the stories as the plug-in reads them through the
//! SDK (text_nodes - Find/Change's own reading of a story): their paragraphs (the text less the return that ends one), the
//! spans (a stretch of one character style other than [None]), the rubies, the footnotes, the tables (column, row, cell -
//! a cell's text its paragraphs) and, for an expression that names run, the runs; where a paragraph, a table or a cell is
//! set (@page, @lines, @overset), @overridden and a cell's @style, read for an expression that can ask them. NOT YET:
//! anchored objects, parent pages (master), a picture's @ppi - an expression that names one is told so beside its answer,
//! so that none of them reads as "the document has none".
//!
//! A position is the story's text model's index - a character outside the BMP is one place there, as InDesign counts it
//! (the DOM's characters too); the text of a table's cells and of the footnotes stands after the story's own, and the
//! DOM reaches it through its cell or its footnote (an answer's path says so).

use std::collections::{HashMap, HashSet};
use std::fmt::Write as _;
use std::time::Duration;

use kid_doctree::{Answer, Attr, Builder, DocTree, Evaluation, Expression, Fault, Kind, Place, RunOptions, Thing};

mod reading;
#[cfg(test)]
mod tests;

/// One table as the plug-in hands it over: its name, its columns' names, its rows (a value each column, as text).
#[derive(Clone, Debug, Default)]
pub struct Table {
    pub name: String,
    pub columns: Vec<String>,
    pub rows: Vec<Vec<String>>,
}

/// What an expression needs read beyond the stories, paragraphs and spans every tree holds.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Wants {
    /// The spreads, the pages and the objects on them.
    pub objects: bool,
    /// The runs, under the paragraphs and the spans.
    pub runs: bool,
    /// Where each paragraph is set - the page it starts on, whether it is overset, its lines (read composed: asked for by
    /// those words alone, and by what reaches every attribute).
    pub places: bool,
    /// How a person reads the objects - their order, their roles, a caption's figure (kid-reading: asked for by those
    /// words alone, and by what reaches every attribute of the objects).
    pub reading: bool,
    /// Whether text is set otherwise than its styles say (@overridden - the styles' "+": asked for by its name alone, and
    /// by what reaches every attribute).
    pub overridden: bool,
    /// A cell's cell style (asked for by a style of a cell, or of what an expression reaches without its name).
    pub cell_style: bool,
    /// The parent pages, each a master element holding its pages and their objects (asked for by its name alone: //page
    /// is the document's pages otherwise - Find/Change's with Include Master Pages off).
    pub masters: bool,
    /// A picture's resolution on the page (asked for by its name alone, and by what reaches every attribute of the
    /// objects).
    pub ppi: bool,
}

/// What a question came to: the words of the answer, and its counts.
#[derive(Debug)]
pub struct Asked {
    pub words: String,
    pub nodes: usize,
    pub values: Vec<String>,
    pub value_count: usize,
}

/// What a node of an answer is in the document: a stretch of a story's text, or an object by its id (a story, a spread, a
/// page, a page item, an image).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Target {
    Text { story: u32, start: i32, end: i32 },
    Object(u32),
}

/// What an answer found, for a script: its first nodes as the document's things (None: a node no thing stands for), how
/// many nodes there were - of them, how many are none of the document's (the document node itself: never handed) -, its
/// values, how many values there were.
#[derive(Debug)]
pub struct Found {
    pub targets: Vec<Option<Target>>,
    pub nodes: usize,
    pub placeless: usize,
    pub values: Vec<String>,
    pub value_count: usize,
}

/// An evaluation's limits and its clock.
#[derive(Clone, Copy, Debug)]
pub struct Limits {
    /// Milliseconds the evaluation may run (0: no limit of its own).
    pub time_limit_ms: u32,
    /// The implicit timezone, in minutes east of UTC.
    pub timezone_minutes: i16,
}

/// The bytes an evaluation may hold.
const MOST_BYTES: u64 = 512 << 20;
/// A value's characters shown.
const VALUE_CUT: usize = 2000;

/// The characters of a value as=json gives (answer_json); past them the value is cut and counted in "values_cut" - a value
/// can be a whole story's text, and the answer goes out in one piece.
const JSON_VALUE_CUT: usize = 10_000;
/// A node's text shown on its line.
const TEXT_CUT: usize = 60;
/// How deep objects stand in one another, at most (a group's group's ...).
const MOST_DEPTH: usize = 64;

/// The elements that stand for the pages and the objects.
const OBJECT_ELEMENTS: [&str; 6] = ["spread", "page", "item", "image", "master", "pasteboard"];
/// The attributes the pages and the objects alone have.
const OBJECT_ATTRIBUTES: [&str; 20] = [
    "n", "type", "name", "label", "layer", "locked", "hidden", "x", "y", "width", "height", "link", "status", "ppi", "parent", "anchored", "order",
    "role", "caption-of", "why",
];
/// The attributes how a person reads the objects says (kid-reading, from the tables text_frames and article_members).
const READING_ATTRIBUTES: [&str; 4] = ["order", "role", "caption-of", "why"];
/// The attributes a run alone has, of those the tree holds.
const RUN_ATTRIBUTES: [&str; 9] = ["font", "fontstyle", "size", "fill", "underline", "strike", "position", "case", "missing"];
/// Find/Change's elements this tree does not hold yet (none since 0.3.4, when the parent pages came in).
const NOT_HELD_ELEMENTS: [&str; 0] = [];
/// Find/Change's attributes this tree does not hold yet (none since 0.3.4, when a picture's resolution and how an object
/// is anchored came in).
const NOT_HELD_ATTRIBUTES: [&str; 0] = [];
/// The attributes where a paragraph is set says (the table paragraph_places).
const PLACE_ATTRIBUTES: [&str; 3] = ["page", "overset", "lines"];
/// The elements text stands in - under story elements, never under the pages and their objects.
const TEXT_ELEMENTS: [&str; 10] = ["story", "paragraph", "span", "run", "ruby", "footnote", "table", "row", "column", "cell"];
/// The words of XPath that name nothing: its operators, the words of for, let, if, some and every, and of the types.
const KEYWORDS: [&str; 34] = [
    "and", "or", "div", "idiv", "mod", "for", "in", "return", "let", "some", "every", "satisfies", "if", "then", "else", "to", "eq", "ne",
    "lt", "le", "gt", "ge", "is", "instance", "of", "cast", "castable", "as", "treat", "union", "intersect", "except", "map", "array",
];
/// Elements a caller brings from the DOM's names, and what the tree calls the same thing (compared in lower case).
const ELEMENT_WORDS: [(&str, &str); 16] = [
    ("textframe", "item[@type = 'text']"), ("frame", "item"), ("pageitem", "item"), ("rectangle", "item"), ("oval", "item"),
    ("polygon", "item"), ("graphicline", "item"), ("group", "item[@type = 'group']"), ("graphic", "image"), ("link", "image/@link"),
    ("layer", "item/@layer"), ("para", "paragraph"), ("text", "paragraph"), ("textstylerange", "run"), ("character", "run"), ("stories", "story"),
];
/// Attributes a caller brings from the DOM's names, and what the tree calls the same thing (compared in lower case).
const ATTRIBUTE_WORDS: [(&str, &str); 27] = [
    ("readingorder", "order"), ("caption", "caption-of"), ("captionof", "caption-of"),
    ("pstyle", "style"), ("cstyle", "style"), ("appliedparagraphstyle", "style"), ("appliedcharacterstyle", "style"),
    ("appliedobjectstyle", "style"), ("paragraphstyle", "style"), ("characterstyle", "style"), ("objectstyle", "style"),
    ("appliedcellstyle", "style"), ("appliedtablestyle", "style"), ("cellstyle", "style"), ("tablestyle", "style"),
    ("bodyrowcount", "rows"), ("columncount", "columns"),
    ("pointsize", "size"), ("appliedfont", "font"), ("fontfamily", "font"), ("fillcolor", "fill"), ("itemlayer", "layer"),
    ("parentpage", "page"), ("filepath", "link"), ("geometricbounds", "x"), ("contents", "the text is the element's own string: contains(., 'x')"),
    ("index", "where a node stands is on its line of the answer"),
];

/// The DOM's classes of what a frame holds as its picture.
const GRAPHIC_CLASSES: [&str; 8] = ["Image", "PDF", "EPS", "ImportedPage", "WMF", "PICT", "SVG", "Graphic"];
/// What stands in a story's text for something that is no text of its own: a footnote, a table, an anchored object.
const MARKERS: [char; 3] = ['\u{4}', '\u{16}', '\u{FFFC}'];

// ---------------------------------------------------------------------------------------------------------------
// What an expression asks for

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Use {
    Element,
    Attribute,
}

/// The expression's ASCII with its comments and its string literals blanked: a word in either asks for nothing.
fn code_of(expression: &str) -> Vec<u8> {
    let mut code: Vec<u8> = expression.chars().map(|c| if c.is_ascii() { c as u8 } else { b' ' }).collect();
    let mut k = 0;
    let mut depth = 0usize;
    while k < code.len() {
        if code[k] == b'(' && code.get(k + 1) == Some(&b':') {
            depth += 1;
            code[k] = b' ';
            code[k + 1] = b' ';
            k += 2;
        } else if depth > 0 && code[k] == b':' && code.get(k + 1) == Some(&b')') {
            depth -= 1;
            code[k] = b' ';
            code[k + 1] = b' ';
            k += 2;
        } else if depth > 0 {
            code[k] = b' ';
            k += 1;
        } else if code[k] == b'\'' || code[k] == b'"' {
            // (a literal runs to its quote again; the quote doubled is one of its characters)
            let quote = code[k];
            code[k] = b' ';
            k += 1;
            while k < code.len() {
                let c = code[k];
                code[k] = b' ';
                k += 1;
                if c == quote {
                    if code.get(k) == Some(&quote) {
                        code[k] = b' ';
                        k += 1;
                        continue;
                    }
                    break;
                }
            }
        } else {
            k += 1;
        }
    }
    code
}

/// The names the code gives to elements and to attributes, in order: not a variable's ($run), a function's (run(...))
/// or an axis's (child::).
fn names_of(code: &[u8]) -> Vec<(Use, String)> {
    let part = |c: u8| c.is_ascii_alphanumeric() || c == b'_' || c == b'-' || c == b'.';
    let mut out = Vec::new();
    let mut k = 0;
    while k < code.len() {
        let c = code[k];
        if !(c.is_ascii_alphabetic() || c == b'_') || (k > 0 && part(code[k - 1])) {
            k += 1;
            continue;
        }
        let start = k;
        while k < code.len() && part(code[k]) {
            k += 1;
        }
        let before = if start > 0 { code[start - 1] } else { b' ' };
        let mut after = k;
        while after < code.len() && code[after].is_ascii_whitespace() {
            after += 1;
        }
        if before == b'$' || code.get(after) == Some(&b'(') || code[after..].starts_with(b"::") {
            continue;
        }
        // (a prefix - xs:integer, map:get - and what stands after one, and a lookup's key - ?a - name nothing of the tree's)
        let prefix = code.get(after) == Some(&b':') && code.get(after + 1) != Some(&b':');
        let local = before == b':' && (start < 2 || code[start - 2] != b':');
        if prefix || local || before == b'?' {
            continue;
        }
        let attribute = before == b'@' || code[..start].ends_with(b"attribute::");
        out.push((if attribute { Use::Attribute } else { Use::Element }, String::from_utf8_lossy(&code[start..k]).into_owned()));
    }
    out
}

/// What an expression needs read. The pages and the objects: for a name of theirs (page - not @page - spread, item,
/// image, pasteboard, or an attribute they alone have), and for what reaches any element (*, node(), element(),
/// serialize). The runs: for the name run alone - with them the text stands under run elements, so what a tree
/// without them answers is another answer (Find/Change's rule).
pub fn wants_of(expression: &str) -> Wants {
    let code = code_of(expression);
    let holds = |word: &str| code.windows(word.len()).any(|w| w == word.as_bytes());
    // (read with no space in it as well: XPath lets one stand between the tokens - "@ *", "attribute :: node()" - and
    // @node() is every attribute as @* is - as Find/Change reads them: its xp-attr-node)
    let bare: Vec<u8> = code.iter().copied().filter(|c| !c.is_ascii_whitespace()).collect();
    let bare_holds = |word: &str| bare.windows(word.len()).any(|w| w == word.as_bytes());
    let any_element = holds("serialize") || holds("*") || bare_holds("node()") || bare_holds("element(");
    let names = names_of(&code);
    let objects = any_element
        || names.iter().any(|(how, name)| match how {
            Use::Element => OBJECT_ELEMENTS.contains(&name.as_str()),
            Use::Attribute => OBJECT_ATTRIBUTES.contains(&name.as_str()),
        });
    let runs = names.iter().any(|(how, name)| *how == Use::Element && name == "run");
    // (what reaches an attribute without its name: a wildcard, a kind test, and serialize - which writes out all it is given)
    let any_attribute = holds("serialize") || bare_holds("@*") || bare_holds("@node(") || bare_holds("attribute::*") || bare_holds("attribute::node")
        || bare_holds("attribute(");
    let places = any_attribute || names.iter().any(|(how, name)| *how == Use::Attribute && PLACE_ATTRIBUTES.contains(&name.as_str()));
    let reading = (any_attribute && objects) || names.iter().any(|(how, name)| *how == Use::Attribute && READING_ATTRIBUTES.contains(&name.as_str()));
    let attribute = |word: &str| names.iter().any(|(how, name)| *how == Use::Attribute && name == word);
    let overridden = any_attribute || attribute("overridden");
    let cell_style = any_attribute || (attribute("style") && (any_element || names.iter().any(|(how, name)| *how == Use::Element && name == "cell")));
    // (the parent pages for an expression that names them; a picture's resolution for one that can ask it)
    let masters = names.iter().any(|(how, name)| *how == Use::Element && name == "master");
    let ppi = (any_attribute && objects) || attribute("ppi");
    Wants { objects, runs, places, reading, overridden, cell_style, masters, ppi }
}

/// The tables a tree for that much is read from, in the order they are read: the index's, and text_nodes - the stories as
/// the plug-in reads them (kid_xpath_reads says how much of them).
pub fn tables_for(wants: &Wants) -> Vec<&'static str> {
    let mut names = vec!["stories", "text_nodes"];
    if wants.objects {
        names.extend(["pages", "items", "layers"]);
        if wants.masters {
            names.push("master_pages");
        }
        if wants.ppi {
            names.push("images");
        }
    }
    if wants.reading {
        names.extend(["text_frames", "article_members", "paragraphs", "runs"]);
    }
    names
}

/// How much of the stories the plug-in reads into text_nodes for that much, as kid_xpath_reads hands it: 1 the runs, 2
/// where the paragraphs, the tables and the cells are set (it composes), 4 whether text is overridden, 8 a cell's style.
pub fn reads_of(wants: &Wants) -> u32 {
    u32::from(wants.runs) | (u32::from(wants.places) << 1) | (u32::from(wants.overridden) << 2) | (u32::from(wants.cell_style) << 3)
}

/// The names an expression gives that Find/Change's tree has and this one does not hold yet, in order, once each
/// (an attribute's with its @).
pub fn not_held(expression: &str) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    for (how, name) in names_of(&code_of(expression)) {
        let said = match how {
            Use::Element if NOT_HELD_ELEMENTS.contains(&name.as_str()) => name,
            Use::Attribute if NOT_HELD_ATTRIBUTES.contains(&name.as_str()) => format!("@{name}"),
            _ => continue,
        };
        if !out.contains(&said) {
            out.push(said);
        }
    }
    out
}

/// The names of Find/Change's tree: its elements and its attributes, held or not yet.
fn vocabulary() -> (Vec<&'static str>, Vec<&'static str>) {
    ((0..256).filter_map(Kind::of).map(Kind::name).collect(), (0..256).filter_map(Attr::of).map(Attr::name).collect())
}

/// How many characters one word is from another (insertions, deletions, changes), in lower case.
fn distance(a: &str, b: &str) -> usize {
    let a: Vec<char> = a.to_lowercase().chars().collect();
    let b: Vec<char> = b.to_lowercase().chars().collect();
    let mut row: Vec<usize> = (0..=b.len()).collect();
    for (i, ca) in a.iter().enumerate() {
        let mut diagonal = row[0];
        row[0] = i + 1;
        for (j, cb) in b.iter().enumerate() {
            let above = row[j + 1];
            row[j + 1] = (above + 1).min(row[j] + 1).min(diagonal + usize::from(ca != cb));
            diagonal = above;
        }
    }
    row[b.len()]
}

/// A use's table of DOM words, its names, the other use's names, and the marks each is written with.
type Sides<'a> = (&'a [(&'a str, &'a str)], &'a [&'a str], &'a [&'a str], &'a str, &'a str);

/// What a name the tree does not have was most likely meant as: the tree's word for a DOM name, a held name a letter
/// or two away (or that the name begins), or the same name of the other use.
fn meant(how: Use, name: &str, elements: &[&str], attributes: &[&str]) -> Option<String> {
    let lower = name.to_lowercase();
    let (words, own, other, own_mark, other_mark): Sides = match how {
        Use::Element => (&ELEMENT_WORDS, elements, attributes, "", "@"),
        Use::Attribute => (&ATTRIBUTE_WORDS, attributes, elements, "@", ""),
    };
    if let Some((_, word)) = words.iter().find(|(dom, _)| *dom == lower) {
        return Some(if word.contains(' ') { (*word).to_owned() } else { format!("{own_mark}{word}?") });
    }
    let held = |n: &&&str| !NOT_HELD_ELEMENTS.contains(*n) && !NOT_HELD_ATTRIBUTES.contains(*n);
    let near = own.iter().filter(held).map(|n| (distance(name, n), *n)).min();
    if let Some((_, n)) = near.filter(|(d, _)| *d <= (lower.chars().count() / 3).max(1)) {
        return Some(format!("{own_mark}{n}?"));
    }
    if let Some(n) = own.iter().filter(held).find(|n| lower.chars().count() >= 3 && n.starts_with(lower.as_str())) {
        return Some(format!("{own_mark}{n}?"));
    }
    other.iter().find(|n| **n == lower).map(|n| format!("{other_mark}{n}?"))
}

/// The names an expression gives that Find/Change's tree does not have at all - a misspelling, a DOM name - each once,
/// with what it was most likely meant as.
pub fn unknown_names(expression: &str) -> Vec<String> {
    let (elements, attributes) = vocabulary();
    let mut out: Vec<String> = Vec::new();
    for (how, name) in names_of(&code_of(expression)) {
        let known = match how {
            Use::Element => elements.contains(&name.as_str()) || KEYWORDS.contains(&name.as_str()),
            Use::Attribute => attributes.contains(&name.as_str()),
        };
        if known {
            continue;
        }
        let said = match (how, meant(how, &name, &elements, &attributes)) {
            (Use::Element, Some(m)) => format!("no element {name} ({m})"),
            (Use::Element, None) => format!("no element {name}"),
            (Use::Attribute, Some(m)) => format!("no attribute @{name} ({m})"),
            (Use::Attribute, None) => format!("no attribute @{name}"),
        };
        if !out.contains(&said) {
            out.push(said);
        }
    }
    out
}

/// Whether an expression walks from the pages or their objects to text - which stands under story elements alone.
fn text_under_objects(expression: &str) -> bool {
    let names = names_of(&code_of(expression));
    let element = |list: &[&str]| names.iter().any(|(how, n)| *how == Use::Element && list.contains(&n.as_str()));
    let joined = names.iter().any(|(how, n)| *how == Use::Attribute && (n == "story" || n == "page"));
    element(&OBJECT_ELEMENTS) && element(&TEXT_ELEMENTS) && !joined
}

/// The style names an expression compares @style with as written: @style = 'X', @style eq "X", @style != 'X' - each once.
fn style_literals(expression: &str) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    let mut rest = expression;
    while let Some(i) = rest.find("@style") {
        rest = &rest[i + "@style".len()..];
        let after = rest.trim_start();
        let Some(after) = ["!=", "=", "eq", "ne"].iter().find_map(|op| after.strip_prefix(op)) else { continue };
        let after = after.trim_start();
        let Some(quote) = after.chars().next().filter(|c| *c == '\'' || *c == '"') else { continue };
        // (a quote written twice is one quote in the name, as XPath reads 'Kohaku''s')
        let mut name = String::new();
        let mut chars = after[1..].chars().peekable();
        let mut closed = false;
        while let Some(c) = chars.next() {
            if c != quote {
                name.push(c);
            } else if chars.next_if_eq(&quote).is_some() {
                name.push(quote);
            } else {
                closed = true;
                break;
            }
        }
        if closed && !out.contains(&name) {
            out.push(name);
        }
    }
    out
}

/// The @style values the tree holds, read off what the answer would say of each element (its head).
fn styles_in(shown: &[Shown]) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    for s in shown {
        let Some(i) = s.head.find(" @style=\"") else { continue };
        let value = &s.head[i + " @style=\"".len()..];
        let mut name = String::new();
        let mut chars = value.chars();
        while let Some(c) = chars.next() {
            match c {
                '\\' => name.extend(chars.next()),
                '"' => break,
                _ => name.push(c),
            }
        }
        if !out.contains(&name) {
            out.push(name);
        }
    }
    out
}

/// (2026-12-16, a tester) A style name compared with @style that no paragraph, span or cell of the tree is set in - an English
/// name in a document whose styles are named in Japanese, a misspelling - finds nothing and said nothing: said, with the names
/// the text is set in.
fn style_notes(expression: &str, shown: &[Shown]) -> Vec<String> {
    let literals = style_literals(expression);
    if literals.is_empty() {
        return Vec::new();
    }
    let present = styles_in(shown);
    let absent: Vec<String> = literals.into_iter().filter(|l| !present.contains(l)).collect();
    if absent.is_empty() {
        return Vec::new();
    }
    let mut names = present;
    names.sort();
    let most = 30;
    let listed = names.iter().take(most).map(|n| format!("'{n}'")).collect::<Vec<_>>().join(", ");
    let more = if names.len() > most { format!(" and {} more", names.len() - most) } else { String::new() };
    vec![format!(
        "no style the text is set in is named {} - @style holds a style's name as the document has it (in the language it was made in); the names it holds: {}{}",
        absent.iter().map(|a| format!("'{a}'")).collect::<Vec<_>>().join(", "),
        if listed.is_empty() { "none".to_owned() } else { listed },
        more
    )]
}

/// The element and attribute names of a node's head ("item @id=\"5\" @class=\"Rectangle\""): its element, its attributes.
fn head_attributes(head: &str) -> (&str, Vec<&str>) {
    let element = head.split(' ').next().unwrap_or("");
    let mut attributes = Vec::new();
    let mut rest = &head[element.len()..];
    while let Some(i) = rest.find(" @") {
        let after = &rest[i + 2..];
        let Some(eq) = after.find("=\"") else { break };
        attributes.push(&after[..eq]);
        // past the value: to its closing quote, a quote after a backslash being one of its characters
        let value = &after[eq + 2..];
        let mut escaped = false;
        let mut end = value.len();
        for (k, c) in value.char_indices() {
            if escaped {
                escaped = false;
            } else if c == '\\' {
                escaped = true;
            } else if c == '"' {
                end = k + 1;
                break;
            }
        }
        rest = &value[end..];
    }
    (element, attributes)
}

/// The attributes each step's predicate asks of its own element, once each: //item[@page = '1'] asks @page of item. An
/// attribute reached by a path in the predicate (parent::page/@name) is another element's, and left out.
fn step_attributes(expression: &str) -> Vec<(String, String)> {
    let code = code_of(expression);
    let word = |c: u8| c.is_ascii_alphanumeric() || c == b'_' || c == b'-';
    let mut out: Vec<(String, String)> = Vec::new();
    for (i, _) in code.iter().enumerate().filter(|(_, c)| **c == b'[') {
        let mut end = i;
        while end > 0 && code[end - 1] == b' ' {
            end -= 1;
        }
        let mut start = end;
        while start > 0 && word(code[start - 1]) {
            start -= 1;
        }
        if start == end || (start > 0 && (code[start - 1] == b'@' || code[start - 1] == b'$' || code[start - 1] == b':')) {
            continue;
        }
        let element = String::from_utf8_lossy(&code[start..end]).into_owned();
        // (an attribute in a predicate of a step inside this one - x[y[@a]] - is y's, and its own '[' says so)
        let (mut brackets, mut parens) = (0usize, 0usize);
        let mut j = i + 1;
        while j < code.len() {
            match code[j] {
                b'[' => brackets += 1,
                b'(' => parens += 1,
                b']' if brackets == 0 => break,
                b']' => brackets -= 1,
                b')' if parens == 0 => break,
                b')' => parens -= 1,
                b'@' if brackets == 0 => {
                    let mut before = j;
                    while before > i + 1 && code[before - 1] == b' ' {
                        before -= 1;
                    }
                    let mut k = j + 1;
                    while k < code.len() && word(code[k]) {
                        k += 1;
                    }
                    let pair = (element.clone(), String::from_utf8_lossy(&code[j + 1..k]).into_owned());
                    if code[before - 1] != b'/' && !pair.1.is_empty() && !out.contains(&pair) {
                        out.push(pair);
                    }
                }
                _ => {}
            }
            j += 1;
        }
    }
    out
}

/// (2026-12-20, a tester's: //item[@page = '1'] found nothing and said nothing - the tree has @page, on paragraphs) An
/// attribute a step asks of its element that no element of that name in the tree carries: said, with what that element
/// carries, where the attribute stands instead, and for a page, how an object is found on one.
fn attribute_notes(expression: &str, shown: &[Shown]) -> Vec<String> {
    let mut notes = Vec::new();
    for (element, attribute) in step_attributes(expression) {
        let mut met = false;
        let mut carried = false;
        let mut its: Vec<&str> = Vec::new();
        let mut elsewhere: Vec<&str> = Vec::new();
        for s in shown {
            let (name, attributes) = head_attributes(&s.head);
            let has = attributes.contains(&attribute.as_str());
            if name == element {
                met = true;
                carried = carried || has;
                for a in attributes {
                    if !its.contains(&a) {
                        its.push(a);
                    }
                }
            } else if has && !elsewhere.contains(&name) {
                elsewhere.push(name);
            }
        }
        if !met || carried {
            continue;
        }
        let mut note = format!(
            "the tree has no {element} with @{attribute} - asked of {element}, it finds nothing; {element} carries {}",
            if its.is_empty() { "none".to_owned() } else { its.iter().map(|a| format!("@{a}")).collect::<Vec<_>>().join(", ") }
        );
        if !elsewhere.is_empty() {
            let _ = write!(note, "; @{attribute} stands on {}", elsewhere.join(", "));
        }
        if attribute == "page" && OBJECT_ELEMENTS.contains(&element.as_str()) {
            let _ = write!(note, " - an object stands under its page: //page[@name = '1']//{element}");
        }
        notes.push(note);
    }
    notes
}

/// A note the answer puts above what was found: a name the tree does not have finds nothing, and the answer is still "ok".
fn loud(note: &str) -> bool {
    note.starts_with("the tree has no ") || note.starts_with("no style the text is set in is named ")
}

/// What the answer says of the expression itself.
fn notes_of(expression: &str, wants: &Wants) -> Vec<String> {
    let mut notes = Vec::new();
    let unknown = unknown_names(expression);
    if !unknown.is_empty() {
        let (elements, attributes) = vocabulary();
        let held = |list: Vec<&str>, not: &[&str]| list.into_iter().filter(|n| !not.contains(n)).collect::<Vec<_>>().join(", ");
        notes.push(format!(
            "the tree has {} - a name it does not have finds nothing; its elements: {}; its attributes: {}",
            unknown.join(", "),
            held(elements, &NOT_HELD_ELEMENTS),
            held(attributes, &NOT_HELD_ATTRIBUTES)
        ));
    }
    let missing = not_held(expression);
    if !missing.is_empty() {
        notes.push(format!(
            "KIDMCP's tree does not hold these yet: {} - what is asked of them finds nothing, whatever the document holds",
            missing.join(", ")
        ));
    }
    let mut run_words: Vec<String> = Vec::new();
    for (how, name) in names_of(&code_of(expression)) {
        let word = format!("@{name}");
        if how == Use::Attribute && RUN_ATTRIBUTES.contains(&name.as_str()) && !run_words.contains(&word) {
            run_words.push(word);
        }
    }
    if !wants.runs && !run_words.is_empty() {
        notes.push(format!(
            "{} stand on run elements, which the tree holds only for an expression that names run: //run[@size = '12']",
            run_words.join(", ")
        ));
    }
    notes
}

// ---------------------------------------------------------------------------------------------------------------
// The tables

/// A table's rows and where its columns stand in them: the needed ones first, in their order, then the optional ones.
struct View<'a> {
    rows: &'a [Vec<String>],
    at: Vec<Option<usize>>,
}

impl<'a> View<'a> {
    fn cell(&self, row: &'a [String], column: usize) -> &'a str {
        self.at.get(column).copied().flatten().and_then(|i| row.get(i)).map_or("", |s| s.as_str())
    }
}

/// The table of that name (None when it was not handed over); a needed column it does not have is a "no".
fn view<'a>(tables: &'a [Table], name: &str, needed: &[&str], optional: &[&str]) -> Result<Option<View<'a>>, String> {
    let Some(table) = tables.iter().find(|t| t.name == name) else {
        return Ok(None);
    };
    let mut at = Vec::new();
    for column in needed {
        match table.columns.iter().position(|c| c == column) {
            Some(i) => at.push(Some(i)),
            None => {
                return Err(format!("the table {name} has no column {column} (its columns: {})", table.columns.join(", ")));
            }
        }
    }
    at.extend(optional.iter().map(|column| table.columns.iter().position(|c| c == column)));
    Ok(Some(View { rows: &table.rows, at }))
}

fn needed<'a>(tables: &'a [Table], name: &str, columns: &[&str], optional: &[&str]) -> Result<View<'a>, String> {
    view(tables, name, columns, optional)?.ok_or_else(|| format!("the table {name} was not handed over"))
}

fn whole(text: &str) -> Option<i64> {
    let t = text.trim();
    t.parse::<i64>().ok().or_else(|| t.parse::<f64>().ok().filter(|v| v.fract() == 0.0 && v.abs() < 9.0e15).map(|v| v as i64))
}

fn real(text: &str) -> Option<f64> {
    text.trim().parse::<f64>().ok().filter(|v| v.is_finite())
}

fn truth(text: &str) -> bool {
    matches!(text.trim().to_ascii_lowercase().as_str(), "1" | "true" | "-1" | "yes")
}

/// A length as Find/Change writes one: three decimals at most, no zeros after them ("72", "12.5").
fn length_words(value: f64) -> String {
    let mut words = format!("{value:.3}");
    if words.contains('.') {
        while words.ends_with('0') {
            words.pop();
        }
        if words.ends_with('.') {
            words.pop();
        }
    }
    if words == "-0" { "0".to_owned() } else { words }
}

/// A link's status as Find/Change words it (ok, missing, modified, embedded), from the DOM's LinkStatus.
fn status_words(raw: &str) -> String {
    let name = raw.trim().rsplit('.').next().unwrap_or("").to_ascii_uppercase();
    match name.as_str() {
        "NORMAL" => "ok",
        "LINK_OUT_OF_DATE" => "modified",
        "LINK_MISSING" | "LINK_INACCESSIBLE" => "missing",
        "LINK_EMBEDDED" => "embedded",
        _ => return raw.trim().to_ascii_lowercase(),
    }
    .to_owned()
}

/// The styles' names as Find/Change writes them (style_names: kind, display - the DOM's name - and path): its
/// untranslated full path, the group's name and the style's joined by ":", [Basic Paragraph] in every language. A
/// name the DOM gives two styles of a kind (one in each of two groups) is kept as it reads.
struct Styles {
    paths: HashMap<(String, String), Option<String>>,
}

impl Styles {
    fn of(tables: &[Table]) -> Result<Self, String> {
        let mut paths: HashMap<(String, String), Option<String>> = HashMap::new();
        if let Some(v) = view(tables, "style_names", &["kind", "display", "path"], &[])? {
            for row in v.rows {
                let key = (v.cell(row, 0).to_owned(), v.cell(row, 1).to_owned());
                let path = v.cell(row, 2).to_owned();
                match paths.get(&key) {
                    Some(Some(known)) if *known != path => {
                        paths.insert(key, None);
                    }
                    Some(_) => {}
                    None => {
                        paths.insert(key, Some(path));
                    }
                }
            }
        }
        Ok(Self { paths })
    }

    fn path(&self, kind: &str, display: &str, notes: &mut Vec<String>) -> String {
        match self.paths.get(&(kind.to_owned(), display.to_owned())) {
            Some(Some(path)) => path.clone(),
            Some(None) => {
                let note = format!("two {kind} styles are named \"{display}\" (in two style groups): @style holds the name alone for both");
                if !notes.contains(&note) {
                    notes.push(note);
                }
                display.to_owned()
            }
            None => display.to_owned(),
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The tree

/// What the answer says of a node: its element and attributes, where it stands, and the DOM's way to it.
struct Shown {
    head: String,
    at: String,
    path: String,
    /// The document's thing it stands for.
    target: Option<Target>,
}

/// An object's target, by its id as a table writes it.
fn object_of(id: &str) -> Option<Target> {
    whole(id).and_then(|v| u32::try_from(v).ok()).map(Target::Object)
}

impl Shown {
    fn line(&self) -> String {
        let mut line = self.head.clone();
        for part in [&self.at, &self.path] {
            if !part.is_empty() {
                line.push_str(" - ");
                line.push_str(part);
            }
        }
        line
    }
}

/// A text as a JSON string, its quotes round it: the quote, the backslash and the control characters escaped.
fn json_text(text: &str) -> String {
    let mut out = String::with_capacity(text.len() + 2);
    out.push('"');
    for c in text.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if u32::from(c) < 0x20 => {
                let _ = write!(out, "\\u{:04x}", u32::from(c));
            }
            c => out.push(c),
        }
    }
    out.push('"');
    out
}

/// A text as a line shows it: returns and tabs written out, a quote escaped, cut at that many characters.
fn shown_text(text: &str, cut: usize) -> String {
    let mut out = String::new();
    for (n, c) in text.chars().enumerate() {
        if n == cut {
            out.push_str("...");
            break;
        }
        match c {
            '\r' => out.push_str("\\r"),
            '\n' => out.push_str("\\n"),
            '\t' => out.push_str("\\t"),
            '"' => out.push_str("\\\""),
            _ => out.push(c),
        }
    }
    out
}

fn text_at(story: u32, start: i32, end: i32, text: &str) -> String {
    format!("story {story} [{start}, {end}) \"{}\"", shown_text(text, TEXT_CUT))
}

/// The tree as it grows, and what each of its nodes is (a node's place carries its number there: Place::tag).
struct Grow {
    builder: Builder,
    shown: Vec<Shown>,
    /// A text node's entry in shown, by its story and its start (the tree gives a text node back by where it stands alone).
    texts: HashMap<(u32, i32), usize>,
    counts: HashMap<&'static str, usize>,
    notes: Vec<String>,
    /// The objects left out for standing more than MOST_DEPTH deep: said in a note, not dropped without a word.
    too_deep: usize,
    /// The objects being placed, from the outermost in: an object never stands under itself, however the tables name
    /// its parents (a parent loop would otherwise be walked down to MOST_DEPTH).
    placing: Vec<usize>,
}

impl Grow {
    fn place(&self, story: u32, start: i32, end: i32) -> Result<Place, String> {
        let tag = u32::try_from(self.shown.len() + 1).map_err(|_| "the tree has too many nodes".to_owned())?;
        Ok(Place { story, start, end, thing: Thing::Text, tag, doc: 0 })
    }

    #[allow(clippy::too_many_arguments)]
    fn open(&mut self, kind: Kind, story: u32, start: i32, end: i32, attrs: &[(Attr, String)], at: String, path: String, target: Option<Target>) -> Result<(), String> {
        let place = self.place(story, start, end)?;
        self.builder.open(kind, Some(place)).map_err(|e| e.message)?;
        let mut head = kind.name().to_owned();
        for (attr, value) in attrs {
            self.builder.attr(*attr, value).map_err(|e| e.message)?;
            let _ = write!(head, " @{}=\"{}\"", attr.name(), shown_text(value, 200));
        }
        self.shown.push(Shown { head, at, path, target });
        *self.counts.entry(kind.name()).or_default() += 1;
        Ok(())
    }

    fn close(&mut self) -> Result<(), String> {
        self.builder.close().map_err(|e| e.message)
    }

    /// Text in the element open, as one node: its parts (start, end, text) where they stand - what lies between two of them
    /// stands for no text of its own -, path the DOM's way to all of it. The node's text, given back.
    fn text(&mut self, story: u32, parts: &[(i32, i32, String)], path: String) -> Result<String, String> {
        let (Some(first), Some(last)) = (parts.first(), parts.last()) else { return Ok(String::new()) };
        let (start, end) = (first.0, last.1);
        let mut words = String::new();
        for (s, e, part) in parts {
            self.builder.text(part, Place::text(story, *s, *e)).map_err(|e| e.message)?;
            words.push_str(part);
        }
        self.texts.insert((story, start), self.shown.len());
        self.shown.push(Shown { head: "text()".to_owned(), at: text_at(story, start, end, &words), path, target: Some(Target::Text { story, start, end }) });
        Ok(words)
    }
}

/// A tree built, and what its nodes are.
struct Made {
    tree: DocTree,
    shown: Vec<Shown>,
    texts: HashMap<(u32, i32), usize>,
    counts: String,
    notes: Vec<String>,
    /// The objects left out for standing more than MOST_DEPTH deep.
    too_deep: usize,
}

fn build(document: &str, tables: &[Table], wants: &Wants) -> Result<Made, String> {
    let styles = Styles::of(tables)?;
    let mut grow = Grow { builder: Builder::new(document), shown: Vec::new(), texts: HashMap::new(), counts: HashMap::new(), notes: Vec::new(), too_deep: 0, placing: Vec::new() };
    let laid = if wants.objects { Some(laid_out(tables, wants)?) } else { None };
    if let Some(laid) = &laid {
        spreads(&mut grow, laid, &styles)?;
    }
    stories(&mut grow, tables, wants, laid.as_ref(), &styles)?;
    if grow.too_deep > 0 {
        grow.notes.push(format!(
            "{} object(s) nested more than {MOST_DEPTH} deep are not in the tree - what is asked of them finds nothing",
            grow.too_deep
        ));
    }
    let counts = ["spread", "page", "pasteboard", "master", "item", "image", "story", "paragraph", "span", "ruby", "footnote", "table", "row", "column", "cell", "run"]
        .iter()
        .filter_map(|kind| grow.counts.get(kind).map(|n| format!("{kind} {n}")))
        .collect::<Vec<_>>()
        .join(", ");
    let tree = grow.builder.finish().map_err(|e| e.message)?;
    Ok(Made { tree, shown: grow.shown, texts: grow.texts, counts, notes: grow.notes, too_deep: grow.too_deep })
}

// The pages and the objects

struct PageRow<'a> {
    id: &'a str,
    name: &'a str,
    offset: i64,
    spread: &'a str,
    master: &'a str,
    top: f64,
    left: f64,
    bottom: Option<f64>,
    right: Option<f64>,
}

struct ItemRow<'a> {
    id: &'a str,
    class: &'a str,
    name: &'a str,
    label: &'a str,
    page_offset: Option<i64>,
    layer: &'a str,
    parent: &'a str,
    parent_class: &'a str,
    bounds: Option<[f64; 4]>,
    visible: bool,
    locked: bool,
    style: &'a str,
    story: &'a str,
    link: &'a str,
    link_status: &'a str,
    rotation: f64,
    fill: &'a str,
    stroke: &'a str,
    /// What the frame is made for: TEXT_TYPE, GRAPHIC_TYPE, UNASSIGNED (or the script's ContentType.GRAPHIC_TYPE).
    content_type: &'a str,
    /// Its page's id (none on a pasteboard, nor in a table that lacks the column): which of a parent's pages it is on.
    page_id: &'a str,
}

/// What the objects of one read stand on and in.
struct Objects<'a> {
    items: Vec<ItemRow<'a>>,
    children: HashMap<&'a str, Vec<usize>>,
    /// A layer's: hidden, locked.
    layers: HashMap<&'a str, (bool, bool)>,
    /// How a person reads each item, by its id (for an expression that asks it).
    readings: HashMap<&'a str, kid_reading::Reading>,
    /// Each item's row, by its id (what an object anchored in text is found by).
    by_id: HashMap<&'a str, usize>,
    /// A picture's resolution on the page, by its id: the lower of its two (for an expression that asks it).
    ppi: HashMap<&'a str, f64>,
}

const ITEM_COLUMNS: [&str; 18] = [
    "id", "class", "name", "label", "page_offset", "layer", "parent", "parent_class", "top", "left", "bottom", "right", "visible", "locked", "style",
    "story", "link", "link_status",
];

/// The pages and the objects of one read: the document's pages in their order, the parent pages - for an expression that
/// names them - each with its parent's name (its offset: its place in its parent), and the objects.
struct Laid<'a> {
    pages: Vec<PageRow<'a>>,
    masters: Vec<(PageRow<'a>, &'a str)>,
    objects: Objects<'a>,
}

impl<'a> Laid<'a> {
    /// The page an object is drawn on: by its page's id - a parent's page too -, or by its page's place among the
    /// document's.
    fn page_of(&self, item: &ItemRow) -> Option<&PageRow<'a>> {
        if !item.page_id.is_empty() {
            let page = self.pages.iter().chain(self.masters.iter().map(|(p, _)| p)).find(|p| p.id == item.page_id);
            if page.is_some() {
                return page;
            }
        }
        item.page_offset.and_then(|offset| self.pages.iter().find(|p| p.offset == offset))
    }
}

fn laid_out<'a>(tables: &'a [Table], wants: &Wants) -> Result<Laid<'a>, String> {
    let pv = needed(tables, "pages", &["id", "name", "offset", "spread", "master", "top", "left"], &["bottom", "right"])?;
    let iv = needed(tables, "items", &ITEM_COLUMNS, &["rotation", "fill", "stroke", "content_type", "page_id"])?;
    let mut pages: Vec<PageRow> = pv
        .rows
        .iter()
        .filter_map(|r| {
            Some(PageRow {
                id: pv.cell(r, 0),
                name: pv.cell(r, 1),
                offset: whole(pv.cell(r, 2))?,
                spread: pv.cell(r, 3),
                master: pv.cell(r, 4),
                top: real(pv.cell(r, 5)).unwrap_or(0.0),
                left: real(pv.cell(r, 6)).unwrap_or(0.0),
                bottom: real(pv.cell(r, 7)),
                right: real(pv.cell(r, 8)),
            })
        })
        .collect();
    pages.sort_by_key(|p| p.offset);
    let mut masters: Vec<(PageRow, &str)> = Vec::new();
    if wants.masters {
        let mv = needed(tables, "master_pages", &["id", "name", "spread", "master_name", "top", "left"], &["based_on", "bottom", "right"])?;
        for r in mv.rows {
            let spread = mv.cell(r, 2);
            let offset = masters.iter().filter(|(p, _)| p.spread == spread).count();
            let page = PageRow {
                id: mv.cell(r, 0),
                name: mv.cell(r, 1),
                offset: i64::try_from(offset).unwrap_or(0),
                spread,
                master: mv.cell(r, 6),
                top: real(mv.cell(r, 4)).unwrap_or(0.0),
                left: real(mv.cell(r, 5)).unwrap_or(0.0),
                bottom: real(mv.cell(r, 7)),
                right: real(mv.cell(r, 8)),
            };
            masters.push((page, mv.cell(r, 3)));
        }
    }
    let items: Vec<ItemRow> = iv
        .rows
        .iter()
        .map(|r| {
            let b = [real(iv.cell(r, 8)), real(iv.cell(r, 9)), real(iv.cell(r, 10)), real(iv.cell(r, 11))];
            ItemRow {
                id: iv.cell(r, 0),
                class: iv.cell(r, 1),
                name: iv.cell(r, 2),
                label: iv.cell(r, 3),
                page_offset: whole(iv.cell(r, 4)),
                layer: iv.cell(r, 5),
                parent: iv.cell(r, 6),
                parent_class: iv.cell(r, 7),
                bounds: match b {
                    [Some(t), Some(l), Some(bo), Some(ri)] => Some([t, l, bo, ri]),
                    _ => None,
                },
                visible: truth(iv.cell(r, 12)),
                locked: truth(iv.cell(r, 13)),
                style: iv.cell(r, 14),
                story: iv.cell(r, 15),
                link: iv.cell(r, 16),
                link_status: iv.cell(r, 17),
                rotation: real(iv.cell(r, 18)).unwrap_or(0.0),
                fill: iv.cell(r, 19),
                stroke: iv.cell(r, 20),
                content_type: iv.cell(r, 21),
                page_id: iv.cell(r, 22),
            }
        })
        .collect();
    // An id twice in the table stands once, by its first row: children are found by id, so a second row would put every
    // object under it in the tree again at each level below (two copies a level: 2^64 at MOST_DEPTH).
    let mut children: HashMap<&str, Vec<usize>> = HashMap::new();
    let mut ids = HashSet::new();
    for (i, item) in items.iter().enumerate() {
        if ids.insert(item.id) && item.parent_class != "Spread" && item.parent_class != "MasterSpread" && item.parent != item.id {
            children.entry(item.parent).or_default().push(i);
        }
    }
    let mut layers = HashMap::new();
    if let Some(lv) = view(tables, "layers", &["name", "visible", "locked"], &[])? {
        for r in lv.rows {
            layers.insert(lv.cell(r, 0), (!truth(lv.cell(r, 1)), truth(lv.cell(r, 2))));
        }
    }
    let by_id = items_by_id(&items);
    let mut ppi = HashMap::new();
    if wants.ppi {
        let gv = needed(tables, "images", &["id", "ppi_x", "ppi_y"], &[])?;
        for r in gv.rows {
            if let (Some(x), Some(y)) = (real(gv.cell(r, 1)), real(gv.cell(r, 2)))
                && x > 0.0
                && y > 0.0
            {
                ppi.insert(gv.cell(r, 0), x.min(y));
            }
        }
    }
    let mut objects = Objects { items, children, layers, readings: HashMap::new(), by_id, ppi };
    if wants.reading {
        objects.readings = reading::readings(tables, &pages, &objects)?;
    }
    Ok(Laid { pages, masters, objects })
}

fn items_by_id<'a>(items: &[ItemRow<'a>]) -> HashMap<&'a str, usize> {
    items.iter().enumerate().map(|(i, item)| (item.id, i)).collect()
}

fn spreads(grow: &mut Grow, laid: &Laid, styles: &Styles) -> Result<(), String> {
    let (pages, objects) = (&laid.pages, &laid.objects);
    let mut spread_n = 0;
    let mut k = 0;
    while k < pages.len() {
        let spread = pages[k].spread;
        let mut end = k;
        while end < pages.len() && pages[end].spread == spread {
            end += 1;
        }
        spread_n += 1;
        grow.open(Kind::Spread, 0, 0, 0, &[(Attr::N, spread_n.to_string())], String::new(), format!("spreads.itemByID({spread})"), object_of(spread))?;
        let on_spread = |item: &ItemRow| item.parent_class == "Spread" && item.parent == spread;
        for page in &pages[k..end] {
            let mut attrs = vec![(Attr::Name, page.name.to_owned()), (Attr::N, (page.offset + 1).to_string())];
            if !page.master.is_empty() {
                attrs.push((Attr::Parent, page.master.to_owned()));
            }
            grow.open(Kind::Page, 0, 0, 0, &attrs, String::new(), format!("pages.itemByID({})", page.id), object_of(page.id))?;
            let at = format!("page \"{}\"", page.name);
            for (i, item) in objects.items.iter().enumerate() {
                if on_spread(item) && item.page_offset == Some(page.offset) {
                    object(grow, objects, i, Some(page), styles, &at, 0, None)?;
                }
            }
            grow.close()?;
        }
        let pasted: Vec<usize> = objects
            .items
            .iter()
            .enumerate()
            .filter(|(_, item)| on_spread(item) && !pages[k..end].iter().any(|p| item.page_offset == Some(p.offset)))
            .map(|(i, _)| i)
            .collect();
        if !pasted.is_empty() {
            let at = format!("the pasteboard of spread {spread_n}");
            grow.open(Kind::Pasteboard, 0, 0, 0, &[], at.clone(), format!("spreads.itemByID({spread})"), object_of(spread))?;
            for i in pasted {
                object(grow, objects, i, None, styles, &at, 0, None)?;
            }
            grow.close()?;
        }
        grow.close()?;
        k = end;
    }
    masters(grow, laid, styles)
}

/// The parent pages, for an expression that names them: a master element each (its name, its place among them), its
/// pages and their objects as a spread's, what stands on none of them under its pasteboard element (Find/Change's).
fn masters(grow: &mut Grow, laid: &Laid, styles: &Styles) -> Result<(), String> {
    let (masters, objects) = (&laid.masters, &laid.objects);
    let mut master_n = 0;
    let mut k = 0;
    while k < masters.len() {
        let (spread, name) = (masters[k].0.spread, masters[k].1);
        let mut end = k;
        while end < masters.len() && masters[end].0.spread == spread {
            end += 1;
        }
        master_n += 1;
        let own = format!("masterSpreads.itemByID({spread})");
        grow.open(Kind::Master, 0, 0, 0, &[(Attr::Name, name.to_owned()), (Attr::N, master_n.to_string())], String::new(), own.clone(), object_of(spread))?;
        let on_spread = |item: &ItemRow| item.parent_class == "MasterSpread" && item.parent == spread;
        for (page, _) in &masters[k..end] {
            let mut attrs = vec![(Attr::Name, page.name.to_owned()), (Attr::N, (page.offset + 1).to_string())];
            if !page.master.is_empty() {
                attrs.push((Attr::Parent, page.master.to_owned()));
            }
            grow.open(Kind::Page, 0, 0, 0, &attrs, String::new(), format!("{own}.pages.itemByID({})", page.id), object_of(page.id))?;
            let at = format!("page {} of the parent \"{name}\"", page.offset + 1);
            for (i, item) in objects.items.iter().enumerate() {
                if on_spread(item) && item.page_id == page.id {
                    object(grow, objects, i, Some(page), styles, &at, 0, None)?;
                }
            }
            grow.close()?;
        }
        let pasted: Vec<usize> = objects
            .items
            .iter()
            .enumerate()
            .filter(|(_, item)| on_spread(item) && !masters[k..end].iter().any(|(p, _)| p.id == item.page_id))
            .map(|(i, _)| i)
            .collect();
        if !pasted.is_empty() {
            let at = format!("the pasteboard of the parent \"{name}\"");
            grow.open(Kind::Pasteboard, 0, 0, 0, &[], at.clone(), own.clone(), object_of(spread))?;
            for i in pasted {
                object(grow, objects, i, None, styles, &at, 0, None)?;
            }
            grow.close()?;
        }
        grow.close()?;
        k = end;
    }
    if !masters.is_empty() {
        grow.notes.push(
            "the parent pages are in the tree (the expression names master): //page and //item take theirs in - //spread/page and \
             //spread//item are the document's alone"
                .to_owned(),
        );
    }
    Ok(())
}

/// How many objects stand at i and under it - counted with a list of its own, not by recursion (the nesting it is asked of
/// is the one too deep to walk), and no more than there are objects.
fn held_below(objects: &Objects, i: usize) -> usize {
    let mut left = vec![i];
    let mut n = 0;
    while let Some(at) = left.pop() {
        n += 1;
        if n >= objects.items.len() {
            break;
        }
        if let Some(kids) = objects.children.get(objects.items[at].id) {
            left.extend(kids.iter().copied());
        }
    }
    n
}

/// Where an object anchored in text stands: its story and its anchor's place [start, end) - with how it is anchored, for
/// the object itself (what it holds, a group's members and a frame's picture, stands there too, with none - Find/Change's).
#[derive(Clone, Copy)]
struct Standing<'s> {
    story: u32,
    start: i32,
    end: i32,
    how: Option<&'s str>,
}

/// An object and what it holds: an item element - or an image element for a frame's picture. On a page: its @x and @y
/// from the page's top-left (the pasteboard's have none - Find/Change's). standing: one anchored in text - its element
/// stands there and says how it is anchored.
#[allow(clippy::too_many_arguments)]
fn object(grow: &mut Grow, objects: &Objects, i: usize, page: Option<&PageRow>, styles: &Styles, at: &str, depth: usize, standing: Option<&Standing>) -> Result<(), String> {
    if depth > MOST_DEPTH {
        grow.too_deep += held_below(objects, i);
        return Ok(());
    }
    let item = &objects.items[i];
    let (story, start, end) = standing.map_or((0, 0, 0), |s| (s.story, s.start, s.end));
    if GRAPHIC_CLASSES.contains(&item.class) {
        let mut attrs = vec![(Attr::Id, item.id.to_owned())];
        if !item.link.is_empty() {
            attrs.push((Attr::Link, item.link.to_owned()));
            attrs.push((Attr::Status, status_words(item.link_status)));
        }
        if let Some(ppi) = objects.ppi.get(item.id) {
            attrs.push((Attr::Ppi, length_words(*ppi)));
        }
        grow.open(Kind::Image, story, start, end, &attrs, at.to_owned(), format!("pageItems.itemByID({}).allGraphics[0]", item.parent), object_of(item.id))?;
        return grow.close();
    }
    let kids = objects.children.get(item.id);
    let graphic = kids.is_some_and(|k| k.iter().any(|&c| GRAPHIC_CLASSES.contains(&objects.items[c].class)));
    let kind = match item.class {
        "Group" => "group",
        "TextFrame" => "text",
        _ if graphic => "graphic",
        _ => "shape",
    };
    let mut attrs = vec![(Attr::Type, kind.to_owned()), (Attr::Id, item.id.to_owned())];
    if let Some(how) = standing.and_then(|s| s.how) {
        attrs.push((Attr::Anchored, how.to_owned()));
    }
    if !item.style.is_empty() {
        let style = styles.path("object", item.style, &mut grow.notes);
        attrs.push((Attr::Style, style));
    }
    for (attr, value) in [(Attr::Name, item.name), (Attr::Label, item.label), (Attr::Layer, item.layer)] {
        if !value.is_empty() {
            attrs.push((attr, value.to_owned()));
        }
    }
    let (layer_hidden, layer_locked) = objects.layers.get(item.layer).copied().unwrap_or((false, false));
    if item.locked || layer_locked {
        attrs.push((Attr::Locked, "true".to_owned()));
    }
    if !item.visible || layer_hidden {
        attrs.push((Attr::Hidden, "true".to_owned()));
    }
    if let Some([top, left, bottom, right]) = item.bounds {
        if let Some(page) = page {
            attrs.push((Attr::X, length_words(left - page.left)));
            attrs.push((Attr::Y, length_words(top - page.top)));
        }
        attrs.push((Attr::Width, length_words(right - left)));
        attrs.push((Attr::Height, length_words(bottom - top)));
    }
    if kind == "text" && !item.story.is_empty() {
        attrs.push((Attr::Story, item.story.to_owned()));
    }
    if let Some(r) = objects.readings.get(item.id) {
        if let Some(n) = r.order {
            attrs.push((Attr::Order, n.to_string()));
        }
        attrs.push((Attr::Role, r.role.name().to_owned()));
        if let Some(figure) = r.caption_of {
            attrs.push((Attr::CaptionOf, figure.to_string()));
        }
        attrs.push((Attr::Why, r.why.clone()));
    }
    grow.open(Kind::Item, story, start, end, &attrs, at.to_owned(), format!("pageItems.itemByID({})", item.id), object_of(item.id))?;
    let within = standing.map(|s| Standing { how: None, ..*s });
    if let Some(kids) = kids {
        grow.placing.push(i);
        for &c in kids {
            if !grow.placing.contains(&c) {
                object(grow, objects, c, page, styles, at, depth + 1, within.as_ref())?;
            }
        }
        grow.placing.pop();
    }
    grow.close()
}

// The stories: each as the plug-in read it (text_nodes)

/// One row of text_nodes - the plug-in's reading of a story, element by element in the order they stand (Find/Change's
/// own reading of a story): an element opened ("o"; "n" for a row or a column that stands nowhere in the text - no cell
/// of its own starts in it), an attribute of the element opened last ("a"), text ("t"), the element open closed ("c"), an
/// object anchored there ("i": what its id, value how it is anchored - inline, custom, above).
struct NodeRow<'a> {
    op: &'a str,
    what: &'a str,
    start: i32,
    end: i32,
    value: &'a str,
}

/// Where the DOM reaches the text inside an element from: a Text whose characters count from origin (a story's own, a
/// cell's, a footnote's), and how many footnotes have stood in it so far (the next one's index among them).
struct Scope {
    text: String,
    origin: i32,
    footnotes: usize,
}

/// An element open: its entry in shown (None: a run, for an expression that does not name run - no element of the tree
/// then), where it stands, the DOM's way to it, its own text as it came (what is in a footnote or a cell is theirs), and
/// whether it opened a scope.
struct Frame {
    kind: Kind,
    shown: Option<usize>,
    nowhere: bool,
    start: i32,
    end: i32,
    path: String,
    own: String,
    scope: bool,
}

/// An element whose attributes are still coming.
struct Pending {
    kind: Kind,
    nowhere: bool,
    start: i32,
    end: i32,
    value: String,
    attrs: Vec<(Attr, String)>,
}

fn kind_named(name: &str) -> Option<Kind> {
    (0..256).filter_map(Kind::of).find(|k| k.name() == name)
}

fn attr_named(name: &str) -> Option<Attr> {
    (0..256).filter_map(Attr::of).find(|a| a.name() == name)
}

/// One story's text_nodes, handed to the tree as they come.
struct Replay<'g, 'w> {
    grow: &'g mut Grow,
    wants: &'w Wants,
    /// The pages and the objects, for an expression that reads them: what an object anchored in the text is.
    laid: Option<&'w Laid<'w>>,
    styles: &'w Styles,
    story: u32,
    frames: Vec<Frame>,
    scopes: Vec<Scope>,
    pending: Option<Pending>,
    /// The text since an element the tree holds last opened or closed: its parts as they stand (start, end, text) - one
    /// text node.
    parts: Vec<(i32, i32, String)>,
    /// The text of the story's first paragraph: what the story's line shows.
    first: Option<String>,
}

impl Replay<'_, '_> {
    fn scope(&self) -> Result<&Scope, String> {
        self.scopes.last().ok_or_else(|| "text_nodes closed more than it opened".to_owned())
    }

    /// The DOM's way to [start, end) of the scope's text.
    fn text_path(&self, start: i32, end: i32) -> Result<String, String> {
        let scope = self.scope()?;
        let from = start - scope.origin;
        Ok(if end > start {
            format!("{}.characters.itemByRange({from}, {})", scope.text, end - 1 - scope.origin)
        } else {
            format!("{}.insertionPoints[{from}]", scope.text)
        })
    }

    /// Whether an attribute is the tree's for this expression: where a paragraph, a table or a cell is set, whether text is
    /// overridden and a cell's style are read for an expression that can ask them alone (Find/Change's rule) - and kept so.
    fn held(&self, attr: Attr, kind: Kind) -> bool {
        match attr {
            Attr::Page | Attr::Overset | Attr::Lines => self.wants.places,
            Attr::Overridden => self.wants.overridden,
            Attr::Style if kind == Kind::Cell => self.wants.cell_style,
            _ => true,
        }
    }

    /// The element whose attributes have come, opened in the tree.
    fn flush_open(&mut self) -> Result<(), String> {
        let Some(p) = self.pending.take() else { return Ok(()) };
        if p.kind == Kind::Run && !self.wants.runs {
            self.frames.push(Frame { kind: p.kind, shown: None, nowhere: false, start: p.start, end: p.end, path: String::new(), own: String::new(), scope: false });
            return Ok(());
        }
        let story = self.story;
        let attrs: Vec<(Attr, String)> = p.attrs.into_iter().filter(|(a, _)| self.held(*a, p.kind)).collect();
        let number = |attr: Attr| attrs.iter().find(|(a, _)| *a == attr).and_then(|(_, v)| whole(v)).unwrap_or(0);
        let table = self.frames.iter().rev().find(|f| f.kind == Kind::Table).map(|f| (f.path.clone(), f.start));
        let in_table = || table.clone().ok_or_else(|| format!("text_nodes opens a {} in no table", p.kind.name()));
        let (mut start, mut end) = (p.start, p.end);
        if p.nowhere {
            if !matches!(p.kind, Kind::Row | Kind::Column) {
                return Err(format!("text_nodes opens a {} that stands nowhere", p.kind.name()));
            }
            // (where its table stands, on none of its characters)
            start = in_table()?.1;
            end = start;
        }
        let text = Some(Target::Text { story, start, end });
        let (path, target, scope) = match p.kind {
            Kind::Table => (format!("{}.tables.itemByID({})", self.scope()?.text, p.value.trim()), object_of(&p.value), None),
            Kind::Row => (format!("{}.rows[{}]", in_table()?.0, number(Attr::N) - 1), None, None),
            Kind::Column => (format!("{}.columns[{}]", in_table()?.0, number(Attr::N) - 1), None, None),
            Kind::Cell => {
                let path = format!("{}.cells.itemByName(\"{}:{}\")", in_table()?.0, number(Attr::Column) - 1, number(Attr::Row) - 1);
                let scope = Scope { text: format!("{path}.texts[0]"), origin: start, footnotes: 0 };
                (path, text, Some(scope))
            }
            Kind::Footnote => {
                let within = self.scopes.last_mut().ok_or_else(|| "text_nodes closed more than it opened".to_owned())?;
                let path = format!("{}.footnotes[{}]", within.text, within.footnotes);
                within.footnotes += 1;
                let scope = Scope { text: format!("{path}.texts[0]"), origin: start, footnotes: 0 };
                (path, text, Some(scope))
            }
            _ => (self.text_path(start, end)?, text, None),
        };
        let shown = self.grow.shown.len();
        let at = if p.nowhere { "stands nowhere in the text: no cell of its own starts in it".to_owned() } else { String::new() };
        self.grow.open(p.kind, story, start, end, &attrs, at, path.clone(), target)?;
        let opened = scope.is_some();
        if let Some(scope) = scope {
            self.scopes.push(scope);
        }
        self.frames.push(Frame { kind: p.kind, shown: Some(shown), nowhere: p.nowhere, start, end, path, own: String::new(), scope: opened });
        Ok(())
    }

    /// The text gathered, as one text node of the element open.
    fn flush_text(&mut self) -> Result<(), String> {
        if self.parts.is_empty() {
            return Ok(());
        }
        let parts = std::mem::take(&mut self.parts);
        let path = self.text_path(parts[0].0, parts[parts.len() - 1].1)?;
        let words = self.grow.text(self.story, &parts, path)?;
        for frame in self.frames.iter_mut().rev() {
            if frame.kind == Kind::Story {
                break;
            }
            frame.own.push_str(&words);
            if matches!(frame.kind, Kind::Footnote | Kind::Cell) {
                break;
            }
        }
        Ok(())
    }

    fn open(&mut self, kind: Kind, nowhere: bool, start: i32, end: i32, value: &str) -> Result<(), String> {
        self.flush_open()?;
        // (text before an element the tree holds is a node of its own; before a run it does not hold, it goes on)
        if kind != Kind::Run || self.wants.runs {
            self.flush_text()?;
        }
        self.pending = Some(Pending { kind, nowhere, start, end, value: value.to_owned(), attrs: Vec::new() });
        Ok(())
    }

    fn attr(&mut self, attr: Attr, value: &str) -> Result<(), String> {
        let pending = self.pending.as_mut().ok_or_else(|| format!("text_nodes gives @{} to no element just opened", attr.name()))?;
        pending.attrs.push((attr, value.to_owned()));
        Ok(())
    }

    /// [start, end) of the story's text: its characters, less what stands for no text of its own (MARKERS) - the parts
    /// round one stand where they do.
    fn text(&mut self, start: i32, end: i32, words: &str) -> Result<(), String> {
        self.flush_open()?;
        let mut at = start;
        for c in words.chars() {
            if !MARKERS.contains(&c) {
                match self.parts.last_mut() {
                    Some(last) if last.1 == at => {
                        last.1 = at + 1;
                        last.2.push(c);
                    }
                    _ => self.parts.push((at, at + 1, c.to_string())),
                }
            }
            at += 1;
        }
        if at != end {
            return Err(format!("text_nodes' text at {start} of story {} is {} character(s) long, its place {}", self.story, at - start, end - start));
        }
        Ok(())
    }

    /// An object anchored in the text at [start, end) - its anchor: its element, with what the objects' tables say of it
    /// for an expression that reads them and bare for one that does not (the text round it is two nodes either way -
    /// Find/Change's: what is text does not turn on what is asked).
    fn anchored(&mut self, item: &str, start: i32, end: i32, how: &str) -> Result<(), String> {
        self.flush_open()?;
        self.flush_text()?;
        let standing = Standing { story: self.story, start, end, how: Some(how) };
        let at = format!("anchored in story {} at {start}", self.story);
        if let Some(laid) = self.laid
            && let Some(&i) = laid.objects.by_id.get(item)
        {
            let page = laid.page_of(&laid.objects.items[i]);
            return object(self.grow, &laid.objects, i, page, self.styles, &at, 0, Some(&standing));
        }
        self.grow.open(Kind::Item, self.story, start, end, &[], at, format!("pageItems.itemByID({item})"), object_of(item))?;
        self.grow.close()
    }

    fn close(&mut self) -> Result<(), String> {
        self.flush_open()?;
        if self.frames.len() <= 1 {
            return Err(format!("text_nodes closes more than it opened in story {}", self.story));
        }
        // (a run the tree does not hold: its text goes on into what follows it)
        if self.frames.last().is_some_and(|f| f.shown.is_none()) {
            self.frames.pop();
            return Ok(());
        }
        self.flush_text()?;
        let frame = self.frames.pop().ok_or_else(|| "text_nodes closed more than it opened".to_owned())?;
        if frame.scope {
            self.scopes.pop();
        }
        if let Some(shown) = frame.shown {
            if !frame.nowhere {
                let story = self.story;
                self.grow.shown[shown].at = match frame.kind {
                    Kind::Table | Kind::Row | Kind::Column => format!("story {story} [{}, {})", frame.start, frame.end),
                    _ => text_at(story, frame.start, frame.end, &frame.own),
                };
            }
            if frame.kind == Kind::Paragraph && self.frames.len() == 1 && self.first.is_none() {
                self.first = Some(frame.own);
            }
            self.grow.close()?;
        }
        Ok(())
    }
}

/// The stories, each with what the plug-in read in it (text_nodes, in the order it read them), as Find/Change's tree holds
/// them: story > paragraph > span, ruby, run, footnote > paragraph ..., table > column, row > cell > paragraph ...
fn stories(grow: &mut Grow, tables: &[Table], wants: &Wants, laid: Option<&Laid>, styles: &Styles) -> Result<(), String> {
    let sv = needed(tables, "stories", &["id"], &["length"])?;
    let nv = needed(tables, "text_nodes", &["story", "op", "what", "start", "end", "value"], &[])?;
    let mut nodes: HashMap<&str, Vec<NodeRow>> = HashMap::new();
    for r in nv.rows {
        let at = |c: usize| whole(nv.cell(r, c)).and_then(|v| i32::try_from(v).ok()).unwrap_or(0);
        let row = NodeRow { op: nv.cell(r, 1).trim(), what: nv.cell(r, 2).trim(), start: at(3), end: at(4), value: nv.cell(r, 5) };
        nodes.entry(nv.cell(r, 0).trim()).or_default().push(row);
    }
    for r in sv.rows {
        let id = sv.cell(r, 0).trim();
        let Ok(story) = id.parse::<u32>() else { continue };
        let rows: &[NodeRow] = nodes.get(id).map_or(&[], |v| v.as_slice());
        let length = whole(sv.cell(r, 1)).and_then(|l| i32::try_from(l).ok()).unwrap_or(0);
        let shown = grow.shown.len();
        let own = format!("stories.itemByID({story})");
        grow.open(Kind::Story, story, 0, length, &[(Attr::Id, story.to_string())], String::new(), own.clone(), Some(Target::Object(story)))?;
        let story_frame = Frame { kind: Kind::Story, shown: Some(shown), nowhere: false, start: 0, end: length, path: own.clone(), own: String::new(), scope: true };
        let mut replay = Replay {
            grow: &mut *grow,
            wants,
            laid,
            styles,
            story,
            frames: vec![story_frame],
            scopes: vec![Scope { text: own, origin: 0, footnotes: 0 }],
            pending: None,
            parts: Vec::new(),
            first: None,
        };
        for row in rows {
            match row.op {
                "o" | "n" => {
                    let kind = kind_named(row.what)
                        .filter(|k| !matches!(k, Kind::Story | Kind::Document))
                        .ok_or_else(|| format!("text_nodes opens no element a story holds: \"{}\"", row.what))?;
                    replay.open(kind, row.op == "n", row.start, row.end, row.value)?;
                }
                "a" => {
                    let attr = attr_named(row.what).ok_or_else(|| format!("text_nodes gives no attribute of the tree's: \"{}\"", row.what))?;
                    replay.attr(attr, row.value)?;
                }
                "t" => replay.text(row.start, row.end, row.value)?,
                "i" => replay.anchored(row.what, row.start, row.end, row.value)?,
                "c" => replay.close()?,
                other => return Err(format!("text_nodes has no step \"{other}\"")),
            }
        }
        replay.flush_open()?;
        replay.flush_text()?;
        if replay.frames.len() != 1 {
            return Err(format!("text_nodes left {} element(s) open in story {story}", replay.frames.len() - 1));
        }
        let first = replay.first.take().unwrap_or_default();
        grow.shown[shown].at = text_at(story, 0, length, &first);
        grow.close()?;
    }
    Ok(())
}

// ---------------------------------------------------------------------------------------------------------------
// The question

fn fault_words(fault: &Fault) -> String {
    if fault.line > 0 {
        format!("{} at line {}, column {}: {}", fault.code, fault.line, fault.column, fault.message)
    } else {
        format!("{}: {}", fault.code, fault.message)
    }
}

/// An expression asked of a document's tree: its evaluation under way on kx's own thread, or ended.
pub struct Question {
    document: String,
    made: Made,
    evaluation: Evaluation,
    /// The expression walks from the pages or their objects to text (said when it finds nothing).
    text_under_objects: bool,
}

/// Builds the tree from the tables and starts the evaluation. A "no": the expression's fault (its code first), or
/// what the tables lack.
pub fn start(document: &str, tables: &[Table], expression: &str, limits: &Limits) -> Result<Question, String> {
    let compiled = Expression::compile(expression).map_err(|f| fault_words(&f))?;
    let wants = wants_of(expression);
    let mut made = build(document, tables, &wants)?;
    made.notes.extend(notes_of(expression, &wants));
    made.notes.extend(style_notes(expression, &made.shown));
    made.notes.extend(attribute_notes(expression, &made.shown));
    let options = RunOptions {
        time_limit_ms: limits.time_limit_ms,
        implicit_timezone_minutes: limits.timezone_minutes,
        max_bytes: MOST_BYTES,
        ..RunOptions::default()
    };
    let evaluation = compiled.start(&made.tree, &options);
    Ok(Question { document: document.to_owned(), made, evaluation, text_under_objects: text_under_objects(expression) })
}

impl Question {
    /// Whether the evaluation has ended, waiting at most timeout for it.
    pub fn wait(&mut self, timeout: Duration) -> bool {
        self.evaluation.wait(timeout).is_some()
    }

    /// Asks the evaluation to stop (it ends with KXLM0002 soon after).
    pub fn cancel(&self) {
        self.evaluation.cancel();
    }

    /// The answer, waited for: a line of counts, a line for each of the first nodes (that many at most), the values,
    /// the notes. A "no": the evaluation's fault, its code first.
    pub fn answer(mut self, shown: usize) -> Result<Asked, String> {
        let answer = self.outcome()?;
        Ok(self.words_of(&answer, shown))
    }

    /// The answer as one JSON object, waited for - the tool's as=json, for a script: what the words say, every value whole and
    /// each node with the thing it stands for. Members are only ever added, never renamed. A "no": the evaluation's fault,
    /// its code first.
    pub fn answer_json(mut self, shown: usize) -> Result<String, String> {
        let answer = self.outcome()?;
        Ok(self.json_of(&answer, shown))
    }

    /// What the answer found, waited for: its first nodes (most of them) as the document's things, and its values. A "no":
    /// the evaluation's fault, its code first.
    pub fn found(mut self, most: usize) -> Result<Found, String> {
        // (what is handed carries no words - a note cannot ride with it, so an answer that would leave objects out is refused)
        if self.made.too_deep > 0 {
            return Err(format!(
                "{} object(s) nested more than {MOST_DEPTH} deep are not in the tree - an answer would leave them out, so none is given",
                self.made.too_deep
            ));
        }
        let answer = self.outcome()?;
        let targets = answer
            .places
            .iter()
            .take(most)
            .map(|place| {
                // (a text node comes back with where it stands - all of it, its parts gathered)
                if place.tag == 0 && place.thing == Thing::Text {
                    Some(Target::Text { story: place.story, start: place.start, end: place.end })
                } else {
                    self.shown_of(place).and_then(|s| s.target)
                }
            })
            .collect();
        Ok(Found {
            targets,
            nodes: answer.places.len() + answer.placeless,
            placeless: answer.placeless,
            values: answer.values.clone(),
            value_count: answer.value_count,
        })
    }

    /// What the answer says of a node: the entry of its number - or, for a text node (which the tree gives back by where it
    /// stands, not by the number it was given), the entry of the text that starts where it does.
    fn shown_of(&self, place: &Place) -> Option<&Shown> {
        match usize::try_from(place.tag).ok().and_then(|t| t.checked_sub(1)) {
            Some(t) => self.made.shown.get(t),
            None if place.thing == Thing::Text => self.made.texts.get(&(place.story, place.start)).and_then(|&i| self.made.shown.get(i)),
            None => None,
        }
    }

    /// The evaluation's outcome, waited for.
    fn outcome(&mut self) -> Result<Answer, String> {
        let outcome = loop {
            if let Some(outcome) = self.evaluation.wait(Duration::from_millis(250)) {
                break outcome.clone();
            }
        };
        outcome.map_err(|f| fault_words(&f))
    }

    fn words_of(&self, answer: &Answer, shown: usize) -> Asked {
        let nodes = answer.places.len() + answer.placeless;
        let mut w = format!("{nodes} node(s), {} value(s) - \"{}\"; the tree: {}", answer.value_count, self.document, self.made.counts);
        // (2026-12-16, a tester: count(//Table) answered "= 0" with the note under it, and was read as no table)
        for note in self.made.notes.iter().filter(|n| loud(n)) {
            let _ = write!(w, "\n[!] {note}");
        }
        for (n, place) in answer.places.iter().take(shown).enumerate() {
            let line = self.shown_of(place).map_or_else(|| "(a node the tree did not number)".to_owned(), Shown::line);
            let _ = write!(w, "\n{}. {line}", n + 1);
        }
        if answer.places.len() > shown {
            let _ = write!(w, "\n... and {} more node(s) - max_nodes shows more", answer.places.len() - shown);
        }
        if answer.placeless > 0 {
            let _ = write!(w, "\n{} node(s) that stand nowhere: the document", answer.placeless);
        }
        if answer.value_count > answer.values.len() {
            let _ = write!(w, "\nthe first {} of {} values - string-join(..., ', ') gives them all as one:", answer.values.len(), answer.value_count);
        }
        for value in &answer.values {
            let _ = write!(w, "\n= {}", shown_text(value, VALUE_CUT));
        }
        for note in self.made.notes.iter().filter(|n| !loud(n)) {
            let _ = write!(w, "\nnote: {note}");
        }
        if self.text_under_objects && nodes == 0 && answer.values.iter().all(|v| v == "0" || v == "false") {
            let _ = write!(
                w,
                "\nnote: text does not stand under pages or items in this tree - paragraphs are children of story elements; a frame's text: \
                 //story[@id = //item[@label = 'x']/@story]/paragraph; a page's text: //paragraph[@page = '2']"
            );
        }
        Asked { words: w, nodes, values: answer.values.clone(), value_count: answer.value_count }
    }

    /// The thing a node of an answer stands for, as found() hands it.
    fn target_of(&self, place: &Place) -> Option<Target> {
        if place.tag == 0 && place.thing == Thing::Text {
            Some(Target::Text { story: place.story, start: place.start, end: place.end })
        } else {
            self.shown_of(place).and_then(|s| s.target)
        }
    }

    /// The words' answer as one JSON object: "document", "nodes" (all of them), "value_count", "tree" (what the tree holds);
    /// "listed" - the first nodes, each its "line" as the words write it, and "story", "start", "end" for a stretch of text or
    /// "id" for an object -, "more_nodes" (not listed), "placeless" (the document node); "values" - those kept, each up to
    /// JSON_VALUE_CUT characters -, "values_cut"; "warnings" (the notes the words open with [!]) and "notes".
    fn json_of(&self, answer: &Answer, shown: usize) -> String {
        let nodes = answer.places.len() + answer.placeless;
        let mut w = format!(
            "{{\"document\":{},\"nodes\":{nodes},\"value_count\":{},\"tree\":{},\"listed\":[",
            json_text(&self.document),
            answer.value_count,
            json_text(&self.made.counts)
        );
        for (n, place) in answer.places.iter().take(shown).enumerate() {
            let line = self.shown_of(place).map_or_else(|| "(a node the tree did not number)".to_owned(), Shown::line);
            let _ = write!(w, "{}{{\"line\":{}", if n > 0 { "," } else { "" }, json_text(&line));
            match self.target_of(place) {
                Some(Target::Text { story, start, end }) => {
                    let _ = write!(w, ",\"story\":{story},\"start\":{start},\"end\":{end}");
                }
                Some(Target::Object(id)) => {
                    let _ = write!(w, ",\"id\":{id}");
                }
                None => {}
            }
            w.push('}');
        }
        let _ = write!(w, "],\"more_nodes\":{},\"placeless\":{},\"values\":[", answer.places.len().saturating_sub(shown), answer.placeless);
        let mut cut = 0usize;
        for (n, value) in answer.values.iter().enumerate() {
            let kept = match value.char_indices().nth(JSON_VALUE_CUT) {
                Some((at, _)) => {
                    cut += 1;
                    &value[..at]
                }
                None => value.as_str(),
            };
            let _ = write!(w, "{}{}", if n > 0 { "," } else { "" }, json_text(kept));
        }
        let _ = write!(w, "],\"values_cut\":{cut}");
        let mut notes: Vec<String> = self.made.notes.iter().filter(|n| !loud(n)).cloned().collect();
        if self.text_under_objects && nodes == 0 && answer.values.iter().all(|v| v == "0" || v == "false") {
            notes.push(
                "text does not stand under pages or items in this tree - paragraphs are children of story elements; a frame's text: \
                 //story[@id = //item[@label = 'x']/@story]/paragraph; a page's text: //paragraph[@page = '2']"
                    .to_owned(),
            );
        }
        let warnings: Vec<&String> = self.made.notes.iter().filter(|n| loud(n)).collect();
        w.push_str(",\"warnings\":[");
        for (n, note) in warnings.iter().enumerate() {
            let _ = write!(w, "{}{}", if n > 0 { "," } else { "" }, json_text(note));
        }
        w.push_str("],\"notes\":[");
        for (n, note) in notes.iter().enumerate() {
            let _ = write!(w, "{}{}", if n > 0 { "," } else { "" }, json_text(note));
        }
        w.push_str("]}");
        w
    }
}

/// start, then the answer waited for (the tests', and a caller's that may block).
pub fn ask(document: &str, tables: &[Table], expression: &str, shown: usize, time_limit_ms: u32) -> Result<Asked, String> {
    start(document, tables, expression, &Limits { time_limit_ms, timezone_minutes: 0 })?.answer(shown)
}
