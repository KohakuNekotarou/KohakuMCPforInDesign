//! The tool's answers over a small document's tables, as KIDMCPIndex hands them over.

use super::*;

fn table(name: &str, columns: &[&str], rows: &[&[&str]]) -> Table {
    Table {
        name: name.to_owned(),
        columns: columns.iter().map(|c| (*c).to_owned()).collect(),
        rows: rows.iter().map(|r| r.iter().map(|v| (*v).to_owned()).collect()).collect(),
    }
}

/// A story's reading as the plug-in hands it over (text_nodes), written as it is read.
struct Nodes {
    story: String,
    rows: Vec<Vec<String>>,
}

impl Nodes {
    fn new() -> Self {
        Self { story: String::new(), rows: Vec::new() }
    }

    fn story(&mut self, id: &str) -> &mut Self {
        id.clone_into(&mut self.story);
        self
    }

    fn row(&mut self, op: &str, what: &str, start: i32, end: i32, value: &str) -> &mut Self {
        let row = [self.story.as_str(), op, what, &start.to_string(), &end.to_string(), value].map(str::to_owned).to_vec();
        self.rows.push(row);
        self
    }

    fn open(&mut self, kind: &str, start: i32, end: i32) -> &mut Self {
        self.row("o", kind, start, end, "")
    }

    fn attr(&mut self, name: &str, value: &str) -> &mut Self {
        self.row("a", name, 0, 0, value)
    }

    fn text(&mut self, start: i32, words: &str) -> &mut Self {
        let end = start + i32::try_from(words.chars().count()).unwrap();
        self.row("t", "", start, end, words)
    }

    fn close(&mut self) -> &mut Self {
        self.row("c", "", 0, 0, "")
    }

    /// A paragraph of one style and one run of text.
    fn paragraph(&mut self, start: i32, style: &str, words: &str) -> &mut Self {
        let end = start + i32::try_from(words.chars().count()).unwrap();
        self.open("paragraph", start, end).attr("style", style).text(start, words).close()
    }

    fn table(&self) -> Table {
        let rows: Vec<Vec<&str>> = self.rows.iter().map(|r| r.iter().map(String::as_str).collect()).collect();
        let rows: Vec<&[&str]> = rows.iter().map(Vec::as_slice).collect();
        table("text_nodes", &["story", "op", "what", "start", "end", "value"], &rows)
    }
}

/// A run of the font the document is set in.
fn run(n: &mut Nodes, start: i32, end: i32, font_style: &str) {
    n.open("run", start, end).attr("font", "小塚明朝 Pr6N").attr("fontstyle", font_style).attr("size", "12").attr("fill", "Black");
}

/// One story of three paragraphs (two headings - the first on page 1, the second on the pasteboard -, then a body with a
/// run of a character style, starting on page 2 and running past the last frame), two pages on two spreads, a text frame, a
/// group holding a frame with a picture, and an oval on the pasteboard.
fn document() -> Vec<Table> {
    let mut n = Nodes::new();
    n.story("10");
    n.open("paragraph", 0, 3).attr("style", "見出し2").attr("page", "1").attr("lines", "1");
    run(&mut n, 0, 3, "R");
    n.text(0, "AAA").close().close();
    n.open("paragraph", 4, 7).attr("style", "見出し2").attr("lines", "1");
    run(&mut n, 4, 7, "R");
    n.text(4, "BBB").close().close();
    n.open("paragraph", 8, 12).attr("style", "[Basic Paragraph]").attr("page", "2").attr("overset", "true").attr("lines", "2");
    run(&mut n, 8, 10, "R");
    n.text(8, "CC").close();
    n.open("span", 10, 12).attr("style", "強調");
    run(&mut n, 10, 12, "B");
    n.text(10, "dd").close().close().close();
    vec![
        table("stories", &["id", "length"], &[&["10", "13"]]),
        n.table(),
        table(
            "pages",
            &["id", "name", "offset", "spread", "master", "top", "left", "bottom", "right"],
            &[&["100", "1", "0", "90", "A-親ページ", "0", "0", "792", "612"], &["101", "2", "1", "91", "A-親ページ", "0", "0", "792", "612"]],
        ),
        table(
            "items",
            &[
                "id", "class", "name", "label", "page", "page_offset", "layer", "parent", "parent_class", "top", "left", "bottom",
                "right", "visible", "locked", "style", "story", "link", "link_status",
            ],
            &[
                &["200", "TextFrame", "", "t1", "1", "0", "L1", "90", "Spread", "10", "20", "110", "220", "1", "0", "[なし]", "10", "", ""],
                &["201", "Group", "", "g", "2", "1", "L1", "91", "Spread", "0", "0", "50", "50", "1", "1", "", "", "", ""],
                &["202", "Rectangle", "", "r", "2", "1", "L1", "201", "Group", "0", "0", "50", "50", "1", "0", "", "", "", ""],
                &["203", "Image", "", "", "2", "1", "L1", "202", "Rectangle", "0", "0", "50", "50", "1", "0", "", "", "a.png", "NORMAL"],
                &["204", "Oval", "", "paste", "", "", "L1", "91", "Spread", "0", "-90", "40", "-50", "0", "0", "", "", "", ""],
                &["205", "Rectangle", "", "master", "A-親ページ", "0", "L1", "80", "MasterSpread", "0", "0", "9", "9", "1", "0", "", "", "", ""],
            ],
        ),
        table("layers", &["id", "name", "visible", "locked"], &[&["5", "L1", "1", "0"]]),
        table(
            "style_names",
            &["kind", "display", "path"],
            &[
                &["paragraph", "[基本段落]", "[Basic Paragraph]"],
                &["paragraph", "見出し2", "見出し2"],
                &["character", "[なし]", "[None]"],
                &["character", "強調", "強調"],
                &["object", "[なし]", "[None]"],
            ],
        ),
    ]
}

/// The answer as the tool's as=json gives it.
fn ask_json(expression: &str) -> String {
    start("test.indd", &document(), expression, &Limits { time_limit_ms: 20_000, timezone_minutes: 0 })
        .and_then(|question| question.answer_json(50))
        .unwrap_or_else(|why| panic!("{expression}: {why}"))
}

#[test]
fn the_answer_as_one_json_object() {
    // (each node its line, quotes escaped, and the stretch of text it stands for)
    let j = ask_json("//paragraph[@style='見出し2']");
    assert!(j.starts_with("{\"document\":\"test.indd\",\"nodes\":2,\"value_count\":0,"), "{j}");
    assert!(j.contains("\"line\":\"paragraph @style=\\\"見出し2\\\""), "{j}");
    assert!(j.contains("\"story\":10,\"start\":0,\"end\":3}"), "{j}");
    assert!(j.contains("\"more_nodes\":0,\"placeless\":0,\"values\":[]"), "{j}");
    assert!(j.ends_with("]}"), "{j}");
    // (an object by its id)
    assert!(ask_json("//item[@label='r']").contains("\"id\":202}"), "{}", ask_json("//item[@label='r']"));
    // (values whole, a quote, a backslash and a return escaped - not cut as the words cut them)
    let long = "x".repeat(500);
    let v = ask_json(&format!("count(//paragraph), 'a\"b\\c\nd', '{long}'"));
    assert!(v.contains(&format!("\"values\":[\"3\",\"a\\\"b\\\\c\\nd\",\"{long}\"],\"values_cut\":0,")), "{v}");
    // (a value past 10,000 characters is cut there, and counted)
    let big = ask_json("string-join(for $i in 1 to 10001 return 'y', '')");
    assert!(big.contains(&format!("\"values\":[\"{}\"],\"values_cut\":1,", "y".repeat(10_000))), "{}", &big[..200]);
    // (the document node stands nowhere)
    assert!(ask_json("/").contains("\"nodes\":1,") && ask_json("/").contains("\"placeless\":1,"), "{}", ask_json("/"));
    // (max_nodes: the rest counted)
    let few = start("test.indd", &document(), "//paragraph", &Limits { time_limit_ms: 20_000, timezone_minutes: 0 }).unwrap().answer_json(1).unwrap();
    assert!(few.contains("\"nodes\":3,") && few.contains("\"more_nodes\":2,"), "{few}");
}

fn ask_ok(expression: &str) -> Asked {
    ask("test.indd", &document(), expression, 50, 20_000).unwrap_or_else(|why| panic!("{expression}: {why}"))
}

/// One story whose paragraph holds an object anchored in it - "aa", the anchor, "bb" - (a frame holding a picture), one
/// page, and a parent of two pages with an object on its second page and one on its pasteboard.
fn laid_document() -> Vec<Table> {
    let mut n = Nodes::new();
    n.story("10");
    n.open("paragraph", 0, 5).attr("style", "[Basic Paragraph]");
    n.text(0, "aa").row("i", "300", 2, 3, "inline").text(3, "bb").close();
    vec![
        table("stories", &["id", "length"], &[&["10", "5"]]),
        n.table(),
        table(
            "pages",
            &["id", "name", "offset", "spread", "master", "top", "left", "bottom", "right"],
            &[&["100", "1", "0", "90", "A-Parent", "0", "0", "792", "612"]],
        ),
        table(
            "master_pages",
            &["id", "name", "spread", "master_name", "based_on", "top", "left", "bottom", "right"],
            &[&["110", "A", "80", "A-Parent", "", "0", "-612", "792", "0"], &["111", "A", "80", "A-Parent", "", "0", "0", "792", "612"]],
        ),
        table(
            "items",
            &[
                "id", "class", "name", "label", "page", "page_offset", "layer", "parent", "parent_class", "top", "left", "bottom",
                "right", "visible", "locked", "style", "story", "link", "link_status", "page_id",
            ],
            &[
                &["300", "Rectangle", "XpInline", "", "1", "0", "L1", "", "Character", "30", "40", "50", "70", "1", "0", "", "", "", "", "100"],
                &["301", "Image", "", "", "1", "0", "L1", "300", "Rectangle", "30", "40", "50", "70", "1", "0", "", "", "pic.tif", "NORMAL", "100"],
                &["205", "Rectangle", "XpMaster", "", "A", "-1", "L1", "80", "MasterSpread", "10", "20", "30", "40", "1", "0", "", "", "", "", "111"],
                &["206", "Oval", "XpMasterPaste", "", "", "", "L1", "80", "MasterSpread", "0", "-900", "10", "-890", "1", "0", "", "", "", "", ""],
            ],
        ),
        table("layers", &["id", "name", "visible", "locked"], &[&["5", "L1", "1", "0"]]),
        table("images", &["id", "ppi_x", "ppi_y"], &[&["301", "96", "72"]]),
        table("style_names", &["kind", "display", "path"], &[&["paragraph", "[基本段落]", "[Basic Paragraph]"], &["object", "[なし]", "[None]"]]),
    ]
}

fn ask_laid(expression: &str) -> Asked {
    ask("laid.indd", &laid_document(), expression, 50, 20_000).unwrap_or_else(|why| panic!("{expression}: {why}"))
}

#[test]
fn an_object_anchored_in_text_stands_in_its_paragraph() {
    let a = ask_laid("//paragraph/item[@anchored = 'inline']");
    assert_eq!(a.nodes, 1, "{}", a.words);
    for part in ["@type=\"graphic\"", "@id=\"300\"", "@anchored=\"inline\"", "@x=\"40\"", "@y=\"30\"", "@name=\"XpInline\"", "anchored in story 10 at 2"] {
        assert!(a.words.contains(part), "{part}: {}", a.words);
    }
    // (its picture, with the picture's resolution: the lower of its two)
    assert_eq!(ask_laid("//paragraph/item/image/@ppi ! string()").values, vec!["72"]);
    assert_eq!(ask_laid("//image[@ppi < 100]/@id ! string()").values, vec!["301"]);
    // (the anchor is no text: the paragraph's text is the text round it - two nodes, whatever the expression asks)
    assert_eq!(ask_laid("string(//paragraph)").values, vec!["aabb"]);
    assert_eq!(ask_laid("count(//paragraph/text())").values, vec!["2"]);
    assert_eq!(ask_laid("count(//paragraph/text()), count(//paragraph/item)").values, vec!["2", "1"]);
    // (it stands in the text, not on its page)
    assert_eq!(ask_laid("count(//page/item), count(//item)").values, vec!["0", "1"]);
}

#[test]
fn the_parent_pages_are_read_for_an_expression_that_names_them() {
    assert_eq!(ask_laid("count(//master), count(//master/page), count(//page), count(//spread/page)").values, vec!["1", "2", "3", "1"]);
    assert_eq!(ask_laid("//master[@n = 1]/page[2]/item/@name ! string()").values, vec!["XpMaster"]);
    assert_eq!(ask_laid("//master/pasteboard/item/@name ! string()").values, vec!["XpMasterPaste"]);
    assert_eq!(ask_laid("//master/@name ! string()").values, vec!["A-Parent"]);
    // (its object stands from its page's top-left)
    assert_eq!(ask_laid("//master/page[2]/item/(@x, @y) ! string()").values, vec!["20", "10"]);
    let a = ask_laid("//master/page");
    assert_eq!(a.nodes, 2, "{}", a.words);
    assert!(a.words.contains("note: the parent pages are in the tree"), "{}", a.words);
    // (an expression that does not name them has the document's alone)
    assert_eq!(ask_laid("count(//page), count(//item)").values, vec!["1", "1"]);
    assert!(!ask_laid("//page").words.contains("parent pages are in the tree"));
}

#[test]
fn a_heading_followed_by_a_heading() {
    let a = ask_ok("//paragraph[@style='見出し2'][following-sibling::paragraph[1]/@style='見出し2']");
    assert_eq!(a.nodes, 1);
    assert!(a.words.contains("paragraph @style=\"見出し2\""), "{}", a.words);
    assert!(a.words.contains("story 10 [0, 3) \"AAA\""), "{}", a.words);
    assert!(a.words.contains("stories.itemByID(10).characters.itemByRange(0, 2)"), "{}", a.words);
}

#[test]
fn values_and_the_paragraphs_own_text() {
    assert_eq!(ask_ok("count(//paragraph)").values, vec!["3".to_owned()]);
    // (its return is not in it - another plug-in's tree)
    assert_eq!(ask_ok("string(//paragraph[1])").values, vec!["AAA".to_owned()]);
    // (the basic paragraph style by its name in every language)
    assert_eq!(ask_ok("string(//paragraph[3]/@style)").values, vec!["[Basic Paragraph]".to_owned()]);
}

#[test]
fn a_span_is_a_run_of_a_character_style() {
    let a = ask_ok("//span");
    assert_eq!(a.nodes, 1);
    assert!(a.words.contains("span @style=\"強調\" - story 10 [10, 12) \"dd\""), "{}", a.words);
    // (no span where the style is none: the body's own text and the span)
    assert_eq!(ask_ok("count(//paragraph[3]/node())").values, vec!["2".to_owned()]);
}

#[test]
fn runs_only_for_an_expression_that_names_them() {
    // (a run that crosses a paragraph's end is cut there)
    assert_eq!(ask_ok("count(//run)").values, vec!["4".to_owned()]);
    assert_eq!(ask_ok("string-join(//run/@fontstyle, ',')").values, vec!["R,R,R,B".to_owned()]);
    assert_eq!(ask_ok("string(//span/run/@font)").values, vec!["小塚明朝 Pr6N".to_owned()]);
}

#[test]
fn the_pages_and_their_objects() {
    assert_eq!(ask_ok("count(//page)").values, vec!["2".to_owned()]);
    assert_eq!(ask_ok("string(//page[@name='2']/@parent)").values, vec!["A-親ページ".to_owned()]);
    assert_eq!(ask_ok("string-join(//item/@type, ',')").values, vec!["text,group,graphic,shape".to_owned()]);
    assert_eq!(ask_ok("string(//page[@name='2']//image/@link)").values, vec!["a.png".to_owned()]);
    // (Find/Change's words for a link's status)
    assert_eq!(ask_ok("string(//image/@status)").values, vec!["ok".to_owned()]);
    assert_eq!(ask_ok("string(//pasteboard/item/@id)").values, vec!["204".to_owned()]);
    assert_eq!(ask_ok("string(//item[@id='204']/@hidden)").values, vec!["true".to_owned()]);
    assert_eq!(ask_ok("string(//item[@id='201']/@locked)").values, vec!["true".to_owned()]);
    assert_eq!(ask_ok("string-join((//item[@id='200']/(@x, @y, @width, @height)), ',')").values, vec!["20,10,200,100".to_owned()]);
    let a = ask_ok("//item[@type='graphic']");
    assert!(a.words.contains("item @type=\"graphic\" @id=\"202\""), "{}", a.words);
    // (a parent page's objects are not in the tree yet)
    assert_eq!(ask_ok("count(//item[@label='master'])").values, vec!["0".to_owned()]);
}

#[test]
fn what_an_expression_needs_read() {
    let w = wants_of("//paragraph");
    assert!(!w.objects && !w.runs);
    assert!(wants_of("//page").objects);
    assert!(!wants_of("//paragraph/@page").objects);
    // (where a paragraph is set: asked for by its words alone - it composes)
    assert!(wants_of("//paragraph/@page").places);
    assert!(wants_of("//paragraph[@overset]").places && wants_of("//paragraph[@lines > 3]").places);
    assert!(wants_of("//paragraph/@*").places && wants_of("serialize(//story)").places);
    // (@node() is every attribute as @* is, and a space may stand between the tokens - Find/Change's xp-attr-node)
    assert!(wants_of("count(//paragraph/@node())").places && wants_of("//paragraph/@ *").overridden);
    assert!(wants_of("//cell/attribute :: node()").cell_style && wants_of("//paragraph / node ()").objects);
    assert!(!wants_of("//page").places && !wants_of("//paragraph").places && !wants_of("//paragraph[contains(., '@page')]").places);
    assert_eq!(tables_for(&wants_of("//paragraph[@page = '2']")), vec!["stories", "text_nodes"]);
    assert_eq!(reads_of(&wants_of("//paragraph[@page = '2']")), 2);
    assert!(wants_of("//*").objects);
    assert!(!wants_of("//*").runs);
    assert!(wants_of("//run").runs);
    assert!(!wants_of("//paragraph[contains(., 'run')]").runs);
    assert!(!wants_of("(: run :) //paragraph").runs);
    assert!(!wants_of("//paragraph[$run]").runs);
    assert_eq!(tables_for(&wants_of("//paragraph")), vec!["stories", "text_nodes"]);
    assert_eq!(reads_of(&wants_of("//paragraph")), 0);
    assert_eq!(tables_for(&wants_of("//item")), vec!["stories", "text_nodes", "pages", "items", "layers"]);
    // (the parent pages for an expression that names them, a picture's resolution for one that can ask it)
    assert_eq!(tables_for(&wants_of("//master/page")), vec!["stories", "text_nodes", "pages", "items", "layers", "master_pages"]);
    assert_eq!(tables_for(&wants_of("//image[@ppi < 300]")), vec!["stories", "text_nodes", "pages", "items", "layers", "images"]);
    assert!(!wants_of("//page").masters && !wants_of("//image").ppi && wants_of("//image/@*").ppi);
    // (how much of the stories is read: the runs 1, where text is set 2, overridden 4, a cell's style 8)
    assert_eq!(reads_of(&wants_of("//run[@overridden]")), 1 | 4);
    assert_eq!(reads_of(&wants_of("//cell[@style = 'Head']")), 8);
    assert_eq!(reads_of(&wants_of("//paragraph[@style = 'Head']")), 0);
    assert_eq!(reads_of(&wants_of("//*[@style = 'Head']")), 8);
    assert_eq!(reads_of(&wants_of("//table/@*")), 2 | 4 | 8);
    // (an attribute the objects alone have asks for them)
    assert!(wants_of("//@layer").objects);
}

#[test]
fn what_the_tree_does_not_hold_yet_is_said() {
    assert!(not_held("//table/row/cell[@rowspan > 1] | //footnote | //ruby/@reading").is_empty());
    assert!(not_held("//paragraph[@overridden][@page = '3'][@lines][@overset]").is_empty());
    // (the parent pages, a picture's resolution and how an object is anchored: held since 0.3.4)
    assert!(not_held("//master//image[@ppi < 300] | //item/@anchored").is_empty());
    assert!(!ask_ok("//footnote").words.contains("does not hold these yet"));
}

#[test]
fn faults_are_said_with_their_code() {
    let why = ask("test.indd", &document(), "//paragraph[", 50, 20_000).unwrap_err();
    assert!(why.starts_with("XPST0003"), "{why}");
    // (a hostile expression ends at a limit, not in a hang)
    let why = ask("test.indd", &document(), "string-join((1 to 100000000) ! string(.), ',')", 50, 20_000).unwrap_err();
    assert!(why.starts_with("KXLM"), "{why}");
    let why = ask("test.indd", &document(), "let $f := function($f, $n) { $f($f, $n + 1) } return $f($f, 0)", 50, 20_000).unwrap_err();
    assert!(why.starts_with("KXLM"), "{why}");
    // (nothing outside the tree)
    assert!(ask("test.indd", &document(), "unparsed-text('C:/Windows/win.ini')", 50, 20_000).is_err());
}

#[test]
fn tables_missing_a_column_are_refused() {
    let mut tables = document();
    tables[1].columns[2] = "kind".to_owned();
    let why = ask("test.indd", &tables, "//paragraph", 50, 20_000).unwrap_err();
    assert!(why.contains("text_nodes") && why.contains("what"), "{why}");
    // (a reading that does not hang together is refused, not made into some tree)
    for broken in [&["10", "c", "", "0", "0", ""][..], &["10", "o", "cel", "0", "0", ""], &["10", "t", "", "0", "5", "AB"], &["10", "o", "paragraph", "0", "1", ""]] {
        let mut tables = document();
        tables[1].rows.push(broken.iter().map(|v| (*v).to_owned()).collect());
        assert!(ask("test.indd", &tables, "//paragraph", 50, 20_000).is_err(), "{broken:?}");
    }
}

#[test]
fn a_style_in_a_group_is_named_by_its_path_and_two_of_one_name_as_they_read() {
    let mut tables = document();
    let names = tables.iter_mut().find(|t| t.name == "style_names").unwrap();
    for (display, path) in [("囲み", "G:囲み"), ("枠", "A:枠"), ("枠", "B:枠")] {
        names.rows.push(["object", display, path].map(str::to_owned).to_vec());
    }
    let items = tables.iter_mut().find(|t| t.name == "items").unwrap();
    items.rows[0][15] = "囲み".to_owned();
    items.rows[2][15] = "枠".to_owned();
    let a = ask("test.indd", &tables, "string-join((//item[@id = '200'], //item[@id = '202'])/@style, '|')", 50, 20_000).unwrap();
    assert_eq!(a.values, vec!["G:囲み|枠".to_owned()]);
    assert!(a.words.contains("two object styles are named \"枠\""), "{}", a.words);
    // (a text's styles come named by their paths as the plug-in read them)
    assert_eq!(ask_ok("string-join(distinct-values(//paragraph/@style), '|')").values, vec!["見出し2|[Basic Paragraph]".to_owned()]);
}

#[test]
fn text_is_cut_in_characters_as_indesign_counts_them_and_markers_are_no_text() {
    // InDesign counts a character outside the BMP as ONE place - a story's length, a paragraph's start and length, the DOM's
    // characters (measured 2026-12-09: three of them before a paragraph put its start at 14, not 17) - so the tree cuts the
    // text in characters, not in UTF-16 units.
    let mut n = Nodes::new();
    n.story("7").open("paragraph", 0, 4).attr("style", "P").text(0, "\u{20BB7}").open("span", 1, 4).attr("style", "C").text(1, "X\u{FFFC}Y").close().close();
    let tables = vec![table("stories", &["id", "length"], &[&["7", "5"]]), n.table()];
    let a = ask("t.indd", &tables, "string(//paragraph)", 50, 20_000).unwrap();
    assert_eq!(a.values, vec!["\u{20BB7}XY".to_owned()]);
    let a = ask("t.indd", &tables, "//paragraph", 50, 20_000).unwrap();
    assert!(a.words.contains("story 7 [0, 4)"), "{}", a.words);
    assert!(a.words.contains("stories.itemByID(7).characters.itemByRange(0, 3)"), "{}", a.words);
    let a = ask("t.indd", &tables, "//span", 50, 20_000).unwrap();
    assert!(a.words.contains("span @style=\"C\" - story 7 [1, 4) \"XY\""), "{}", a.words);
    assert!(a.words.contains("stories.itemByID(7).characters.itemByRange(1, 3)"), "{}", a.words);
}

#[test]
fn many_values_are_counted_and_the_first_kept() {
    let a = ask_ok("for $i in 1 to 20 return $i");
    assert_eq!(a.value_count, 20);
    assert_eq!(a.values.len(), 16);
    assert!(a.words.contains("the first 16 of 20 values"), "{}", a.words);
}

#[test]
fn a_name_the_tree_does_not_have_is_said_with_the_nearest() {
    let a = ask_ok("//paragrah");
    assert!(a.words.contains("no element paragrah (paragraph?)"), "{}", a.words);
    assert!(a.words.contains("its elements: "), "{}", a.words);
    let a = ask_ok("//paragraph[@pstyle = '見出し2']");
    assert!(a.words.contains("no attribute @pstyle (@style?)"), "{}", a.words);
    let a = ask_ok("//para");
    assert!(a.words.contains("no element para (paragraph?)"), "{}", a.words);
}

#[test]
fn a_dom_name_is_told_its_name_in_the_tree() {
    let a = ask_ok("//textFrame");
    assert!(a.words.contains("no element textFrame (item"), "{}", a.words);
    let a = ask_ok("//paragraph[@appliedParagraphStyle = 'x']");
    assert!(a.words.contains("no attribute @appliedParagraphStyle (@style?)"), "{}", a.words);
}

#[test]
fn keywords_functions_types_and_known_names_are_not_said() {
    for e in [
        "for $s in distinct-values(//paragraph/@style) return $s || ': ' || count(//paragraph[@style = $s])",
        "//paragraph[1] instance of element(paragraph)",
        "xs:integer('3') + 1",
        "if (count(//span) gt 0) then 'y' else 'n'",
        "//item[@x div 2 > 1 and @y mod 2 = 0 or @width idiv 3 ne 1]",
        "map { 'a': 1 }?a",
        "every $p in //paragraph satisfies $p/@style",
        "some $p in //paragraph satisfies $p/@style eq 'x'",
        "let $n := 2 return //paragraph[$n] treat as element()",
        "('3' cast as xs:integer) + 1, '4' castable as xs:integer, (1 to 3) ! string()",
        "//paragraph union //span intersect //paragraph except //run",
        "//paragraph/following-sibling::paragraph/ancestor-or-self::story/@id",
        "//item[@label = 'g']/@type | //image/@status | //item/@hidden",
    ] {
        let a = ask_ok(e);
        assert!(!a.words.contains("the tree has no"), "{e}: {}", a.words);
    }
}

#[test]
fn text_looked_for_under_a_page_is_pointed_to_its_story() {
    let a = ask_ok("//page[2]//paragraph");
    assert!(a.words.contains("text does not stand under pages or items"), "{}", a.words);
    assert!(a.words.contains("a page's text: //paragraph[@page = '2']"), "{}", a.words);
    let a = ask_ok("count(//item[@label = 't1']//paragraph)");
    assert!(a.words.contains("text does not stand under pages or items"), "{}", a.words);
    let a = ask_ok("(count(//page), count(//paragraph))");
    assert!(!a.words.contains("text does not stand under"), "{}", a.words);
}

#[test]
fn a_name_the_tree_does_not_have_is_said_above_the_answer() {
    // (an element's name in another case: said before the value, not under it)
    let a = ask_ok("count(//Table)");
    assert_eq!(a.values, vec!["0"]);
    let warned = a.words.find("[!] the tree has no element Table (table?)").unwrap_or_else(|| panic!("{}", a.words));
    assert!(warned < a.words.find("= 0").unwrap(), "{}", a.words);
    // (a style no text is set in: said, with the names the text holds)
    let a = ask_ok("//paragraph[@style = 'Heading 1']");
    assert_eq!(a.nodes, 0);
    assert!(a.words.contains("[!] no style the text is set in is named 'Heading 1'"), "{}", a.words);
    assert!(a.words.contains("'見出し2'"), "{}", a.words);
    // (one it holds says nothing)
    assert!(!ask_ok("//paragraph[@style = '見出し2']").words.contains("no style the text"));
    assert_eq!(style_literals("//p[@style='A'] | //s[@style eq \"B\"] | //c[@style != 'A']"), vec!["A", "B"]);
    assert_eq!(style_literals("//p[@style = 'Kohaku''s'] | //p[@style = \"say \"\"hi\"\"\"]"), vec!["Kohaku's", "say \"hi\""]);
}

#[test]
fn a_paragraph_says_the_page_it_starts_on_whether_it_is_overset_and_its_lines() {
    let a = ask_ok("//paragraph[@page = '2']");
    assert_eq!(a.nodes, 1, "{}", a.words);
    assert!(a.words.contains("@page=\"2\" @overset=\"true\" @lines=\"2\""), "{}", a.words);
    assert!(!a.words.contains("does not hold these yet") && !a.words.contains("the tree has no"), "{}", a.words);
    // (on the pasteboard: no @page; set in its frame: no @overset)
    assert_eq!(ask_ok("(count(//paragraph[@page]), count(//paragraph[@overset]), sum(//paragraph/@lines))").values, vec!["2", "1", "4"]);
    // (headings on a page, as one asks it)
    assert_eq!(ask_ok("//paragraph[@page = '1'][@style = '見出し2']").nodes, 1);
    // (an expression that does not ask them is not given them: they are read composed)
    assert!(!ask_ok("//paragraph[3]").words.contains("@page"));
}

#[test]
fn what_an_answer_found_is_handed_as_the_documents_things() {
    let found = |expression: &str, most: usize| {
        start("test.indd", &document(), expression, &Limits { time_limit_ms: 20_000, timezone_minutes: 0 })
            .and_then(|question| question.found(most))
            .unwrap_or_else(|why| panic!("{expression}: {why}"))
    };
    // (a paragraph: its text less its return; a span: its stretch)
    let f = found("//paragraph[@style = '見出し2']", 100);
    assert_eq!(f.targets, vec![Some(Target::Text { story: 10, start: 0, end: 3 }), Some(Target::Text { story: 10, start: 4, end: 7 })]);
    assert_eq!((f.nodes, f.value_count), (2, 0));
    assert_eq!(found("//span", 100).targets, vec![Some(Target::Text { story: 10, start: 10, end: 12 })]);
    // (a text node: its stretch - the paragraph's own text, not its span's)
    assert_eq!(found("//paragraph[3]/text()", 100).targets, vec![Some(Target::Text { story: 10, start: 8, end: 10 })]);
    let a = ask_ok("//paragraph[3]/text()");
    assert!(a.words.contains("text() - story 10 [8, 10) \"CC\" - stories.itemByID(10).characters.itemByRange(8, 9)"), "{}", a.words);
    // (a story, a page, an item, a picture: by its id)
    assert_eq!(found("//story", 100).targets, vec![Some(Target::Object(10))]);
    assert_eq!(found("(//page)[2]", 100).targets, vec![Some(Target::Object(101))]);
    assert_eq!(found("//spread[2]/page/..", 100).targets, vec![Some(Target::Object(91))]);
    assert_eq!(found("//item[@label = 't1']", 100).targets, vec![Some(Target::Object(200))]);
    assert_eq!(found("//image", 100).targets, vec![Some(Target::Object(203))]);
    // (values come as values)
    let f = found("count(//paragraph), //paragraph[1]/@style ! string()", 100);
    assert!(f.targets.is_empty());
    assert_eq!(f.values, vec!["3", "見出し2"]);
    // (no more than asked for are handed - how many there were is said)
    let f = found("//paragraph", 2);
    assert_eq!((f.targets.len(), f.nodes, f.placeless), (2, 3, 0));
    // (a node that is none of the document's things - the document node itself - is counted apart, never handed)
    let f = found("/, //story", 100);
    assert_eq!((f.targets.clone(), f.nodes, f.placeless), (vec![Some(Target::Object(10))], 2, 1));
    // (a fault is the expression's, its code first)
    let why = start("test.indd", &document(), "//paragraph[", &Limits { time_limit_ms: 20_000, timezone_minutes: 0 }).and_then(|q| q.found(10)).unwrap_err();
    assert!(why.starts_with("XPST0003"), "{why}");
}

/// A page with a picture, a short small text just under it and a long body below, with the text frames' table.
fn laid_out(body: &str) -> Vec<Table> {
    let item_columns = [
        "id", "class", "name", "label", "page", "page_offset", "layer", "parent", "parent_class", "top", "left", "bottom", "right",
        "visible", "locked", "style", "story", "link", "link_status",
    ];
    vec![
        table("stories", &["id", "length", "contents"], &[&["20", "30", "A view of the harbour at dawn\r"], &["21", "1500", body]]),
        {
            let mut n = Nodes::new();
            n.story("20").paragraph(0, "P1", "A view of the harbour at dawn");
            n.story("21").paragraph(0, "P2", body.trim_end_matches('\r'));
            n.table()
        },
        table(
            "paragraphs",
            &["story", "n", "start", "length", "style", "contents"],
            &[&["20", "0", "0", "30", "P1", "A view of the harbour at dawn\r"], &["21", "0", "0", "1500", "P2", body]],
        ),
        table(
            "runs",
            &["story", "n", "start", "length", "font", "font_style", "size", "char_style", "para_style", "fill", "contents"],
            &[
                &["20", "0", "0", "30", "F", "R", "8", "[なし]", "P1", "Black", "A view of the harbour at dawn\r"],
                &["21", "0", "0", "1500", "F", "R", "10", "[なし]", "P2", "Black", body],
            ],
        ),
        table("pages", &["id", "name", "offset", "spread", "master", "top", "left", "bottom", "right"], &[&["100", "1", "0", "90", "", "0", "0", "800", "600"]]),
        table(
            "items",
            &item_columns,
            &[
                &["300", "Rectangle", "", "", "1", "0", "L1", "90", "Spread", "40", "40", "400", "560", "1", "0", "", "", "", ""],
                &["301", "Image", "", "", "1", "0", "L1", "300", "Rectangle", "40", "40", "400", "560", "1", "0", "", "", "a.png", "NORMAL"],
                &["302", "TextFrame", "", "", "1", "0", "L1", "90", "Spread", "406", "40", "430", "560", "1", "0", "", "20", "", ""],
                &["303", "TextFrame", "", "", "1", "0", "L1", "90", "Spread", "460", "40", "760", "560", "1", "0", "", "21", "", ""],
            ],
        ),
        table(
            "text_frames",
            &["story", "n", "id", "class", "columns", "vertical"],
            &[&["20", "0", "302", "TextFrame", "1", "0"], &["21", "0", "303", "TextFrame", "1", "0"]],
        ),
        table("layers", &["id", "name", "visible", "locked"], &[&["5", "L1", "1", "0"]]),
    ]
}

#[test]
fn reading_order_is_asked_only_when_named() {
    assert!(!tables_for(&wants_of("//item")).contains(&"text_frames"));
    assert!(!wants_of("//item[@x > 3]").reading);
    assert!(tables_for(&wants_of("//item[@order]")).contains(&"text_frames"));
    assert!(tables_for(&wants_of("//item[@role = 'caption']")).contains(&"article_members"));
    let caption = wants_of("//*[@caption-of]");
    assert!(caption.reading && caption.objects);
    assert!(wants_of("//item/@*").reading);
}

#[test]
fn items_carry_their_order_and_role() {
    let body = format!("{}\r", "w".repeat(1499));
    let tables = laid_out(&body);
    let values = |e: &str| ask("t.indd", &tables, e, 50, 20_000).unwrap_or_else(|why| panic!("{e}: {why}")).values;
    assert_eq!(values("string-join(for $n in 1 to 3 return string(//item[@order = $n]/@id), ',')"), vec!["300,302,303".to_owned()]);
    assert_eq!(values("string(//item[@role = 'caption']/@caption-of)"), vec!["300".to_owned()]);
    assert_eq!(values("string(//item[@id = '300']/@role)"), vec!["figure".to_owned()]);
    assert_eq!(values("string(//item[@id = '303']/@role)"), vec!["body".to_owned()]);
    let why = values("string(//item[@id = '302']/@why)");
    assert!(why[0].starts_with("likely: below figure 300 by 6pt"), "{why:?}");
}

#[test]
fn an_unknown_reading_name_says_the_nearest() {
    assert!(unknown_names("//item[@roll = 'caption']").contains(&"no attribute @roll (@role?)".to_owned()), "{:?}", unknown_names("//item[@roll]"));
    assert!(unknown_names("//item[@readingOrder]").iter().any(|n| n.contains("@order?")), "{:?}", unknown_names("//item[@readingOrder]"));
}

#[test]
fn a_direction_the_index_could_not_read_is_horizontal() {
    let body = format!("{}\r", "w".repeat(1499));
    let mut tables = laid_out(&body);
    let frames = tables.iter_mut().find(|t| t.name == "text_frames").unwrap();
    for row in &mut frames.rows {
        row[5] = "null".to_owned();
    }
    // the two texts side by side under the picture: left to right if horizontal, right to left if vertical
    let items = tables.iter_mut().find(|t| t.name == "items").unwrap();
    for (id, bounds) in [("302", ["406", "40", "760", "280"]), ("303", ["406", "300", "760", "560"])] {
        let row = items.rows.iter_mut().find(|r| r[0] == id).unwrap();
        for (k, v) in bounds.iter().enumerate() {
            row[9 + k] = (*v).to_owned();
        }
    }
    let values = |e: &str| ask("t.indd", &tables, e, 50, 20_000).unwrap_or_else(|why| panic!("{e}: {why}")).values;
    // read as vertical, the body (most of the characters) would turn the page right to left - and the order with it
    assert_eq!(values("string-join(for $n in 1 to 3 return string(//item[@order = $n]/@id), ',')"), vec!["300,302,303".to_owned()]);
}

#[test]
fn a_story_the_index_says_is_vertical_is_read_right_to_left() {
    let body = format!("{}\r", "w".repeat(1499));
    let mut tables = laid_out(&body);
    let frames = tables.iter_mut().find(|t| t.name == "text_frames").unwrap();
    for row in &mut frames.rows {
        row[5] = "1".to_owned();
    }
    // the two texts side by side under the picture: left to right if horizontal, right to left if vertical
    let items = tables.iter_mut().find(|t| t.name == "items").unwrap();
    for (id, bounds) in [("302", ["406", "40", "760", "280"]), ("303", ["406", "300", "760", "560"])] {
        let row = items.rows.iter_mut().find(|r| r[0] == id).unwrap();
        for (k, v) in bounds.iter().enumerate() {
            row[9 + k] = (*v).to_owned();
        }
    }
    let values = |e: &str| ask("t.indd", &tables, e, 50, 20_000).unwrap_or_else(|why| panic!("{e}: {why}")).values;
    // the two texts side by side: the right one first
    let order = values("string-join(for $n in 1 to 3 return string(//item[@order = $n]/@id), ',')");
    let order = order[0].split(',').collect::<Vec<_>>();
    let at = |id: &str| order.iter().position(|o| *o == id).unwrap_or_else(|| panic!("{id} not in {order:?}"));
    assert!(at("303") < at("302"), "{order:?}");
}

#[test]
fn an_empty_frame_made_for_a_picture_is_read_as_one_at_any_size() {
    let body = format!("{}\r", "w".repeat(1499));
    let mut tables = laid_out(&body);
    // the picture taken out of its frame, the frame made a 60pt thumbnail with the caption under it
    let items = tables.iter_mut().find(|t| t.name == "items").unwrap();
    items.rows.retain(|r| r[0] != "301");
    items.columns.extend(["fill", "content_type"].map(str::to_owned));
    for row in &mut items.rows {
        let (fill, kind) = if row[0] == "300" { ("Paper", "GRAPHIC_TYPE") } else { ("None", "TEXT_TYPE") };
        row.extend([fill.to_owned(), kind.to_owned()]);
    }
    for (id, bounds) in [("300", ["40", "40", "100", "100"]), ("302", ["106", "40", "118", "100"])] {
        let row = items.rows.iter_mut().find(|r| r[0] == id).unwrap();
        for (k, v) in bounds.iter().enumerate() {
            row[9 + k] = (*v).to_owned();
        }
    }
    let values = |e: &str| ask("t.indd", &tables, e, 50, 20_000).unwrap_or_else(|why| panic!("{e}: {why}")).values;
    assert_eq!(values("string(//item[@id = '300']/@role)"), vec!["figure".to_owned()], "{:?}", values("string(//item[@id = '300']/@why)"));
    assert_eq!(values("string(//item[@id = '302']/@caption-of)"), vec!["300".to_owned()]);
}

#[test]
fn what_lies_deeper_than_the_tree_goes_is_counted() {
    let mut tables = document();
    let items = tables.iter_mut().find(|t| t.name == "items").unwrap();
    // seventy groups, each inside the one before, and a rectangle in the last: 71 objects on the first page
    for k in 0..71u32 {
        let id = (300 + k).to_string();
        let (parent, parent_class) = if k == 0 { ("90".to_owned(), "Spread") } else { ((299 + k).to_string(), "Group") };
        let class = if k == 70 { "Rectangle" } else { "Group" };
        let row = [id.as_str(), class, "", "", "1", "0", "L1", parent.as_str(), parent_class, "0", "0", "10", "10", "1", "0", "", "", "", ""];
        items.rows.push(row.iter().map(|v| (*v).to_owned()).collect());
    }
    let a = ask("test.indd", &tables, "count(//item)", 50, 20_000).unwrap();
    let held: usize = a.values[0].parse().unwrap();
    assert!(held < 75, "{}", a.words);
    assert!(a.words.contains(&format!("{} object(s) nested more than 64 deep", 75 - held)), "{}", a.words);
    // (a document without such nesting says nothing of it)
    assert!(!ask_ok("count(//item)").words.contains("more than 64 deep"));
    // (what a script's kesXPath is handed carries no words: it is refused, not answered short)
    let limits = Limits { time_limit_ms: 20_000, timezone_minutes: 0 };
    let why = start("test.indd", &tables, "count(//item)", &limits).and_then(|q| q.found(10)).map(|f| f.values).unwrap_err();
    assert!(why.contains("6 object(s) nested more than 64 deep"), "{why}");
    // (an expression that does not read the objects is answered as before)
    assert!(start("test.indd", &tables, "count(//paragraph)", &limits).and_then(|q| q.found(10)).is_ok());
}

/// A story of two paragraphs, the second holding a table of two rows and two columns - its header row's second cell
/// holding a paragraph with a footnote; the cells' text stands after the story's own, each cell's a thread of its own.
fn with_a_table() -> Vec<Table> {
    let mut n = Nodes::new();
    n.story("30").paragraph(0, "P", "Intro");
    n.open("paragraph", 6, 7).attr("style", "P").attr("page", "1").attr("lines", "3");
    n.row("o", "table", 6, 7, "500").attr("style", "表").attr("rows", "2").attr("columns", "2").attr("page", "1");
    n.open("column", 20, 22).attr("n", "1").close();
    n.open("column", 23, 25).attr("n", "2").close();
    n.open("row", 20, 25).attr("n", "1").attr("type", "header");
    n.open("cell", 20, 22).attr("row", "1").attr("column", "1").attr("rowspan", "1").attr("colspan", "1").attr("style", "見出しセル");
    n.paragraph(20, "P", "A1").close();
    n.open("cell", 23, 25).attr("row", "1").attr("column", "2").attr("rowspan", "1").attr("colspan", "1");
    n.paragraph(23, "P", "B1").close();
    n.close();
    n.open("row", 26, 31).attr("n", "2").attr("type", "body");
    n.open("cell", 26, 28).attr("row", "2").attr("column", "1").attr("rowspan", "1").attr("colspan", "2");
    n.paragraph(26, "P", "A2").close();
    n.close();
    n.close().close();
    let mut tables = document();
    tables[0].rows.push(["30", "8"].map(str::to_owned).to_vec());
    tables[1].rows.extend(n.rows.iter().cloned());
    tables
}

#[test]
fn tables_rows_columns_and_cells() {
    let tables = with_a_table();
    let at = |expression: &str| ask("t.indd", &tables, expression, 50, 20_000).unwrap_or_else(|why| panic!("{expression}: {why}"));
    assert_eq!(at("(count(//table), count(//row), count(//column), count(//cell))").values, vec!["1", "2", "2", "3"]);
    assert_eq!(at("string-join((//table/@rows, //table/@columns, //table/@style), ',')").values, vec!["2,2,表"]);
    assert_eq!(at("string(//row[@type = 'header']/cell[2])").values, vec!["B1"]);
    assert_eq!(at("string(//cell[@colspan = 2]/paragraph)").values, vec!["A2"]);
    // (a cell's paragraphs are paragraphs: //paragraph reaches them; the story's own are its children)
    assert_eq!(at("(count(//story[@id = '30']/paragraph), count(//story[@id = '30']//paragraph))").values, vec!["2", "5"]);
    // (where the DOM reaches each: the table by its id, a row and a column by their index, a cell by its name, the text in a cell
    // through the cell)
    let a = at("//cell[@row = 2][@column = 1]");
    assert!(a.words.contains("stories.itemByID(30).tables.itemByID(500).cells.itemByName(\"0:1\")"), "{}", a.words);
    assert!(a.words.contains("story 30 [26, 28) \"A2\""), "{}", a.words);
    let a = at("//row[1]/cell[2]/paragraph");
    assert!(a.words.contains("tables.itemByID(500).cells.itemByName(\"1:0\").texts[0].characters.itemByRange(0, 1)"), "{}", a.words);
    assert!(at("//row[2]").words.contains("stories.itemByID(30).tables.itemByID(500).rows[1]"));
    assert!(at("//column[2]").words.contains("tables.itemByID(500).columns[1]"));
    // (a paragraph holding a table: its own text is none of the cells')
    assert!(at("//story[@id = '30']/paragraph[2]").words.contains("story 30 [6, 7) \"\""), "{}", at("//story[@id = '30']/paragraph[2]").words);
    // (a cell's style only for an expression that asks it - it is read cell by cell)
    assert!(!at("(//cell)[1]").words.contains("見出しセル"));
    assert_eq!(at("string((//cell)[1]/@style)").values, vec!["見出しセル"]);
    // (handed to a script: the table as itself, a cell as its text, a row as nothing)
    let found = |expression: &str| start("t.indd", &tables, expression, &Limits { time_limit_ms: 20_000, timezone_minutes: 0 }).and_then(|q| q.found(10)).unwrap();
    assert_eq!(found("//table").targets, vec![Some(Target::Object(500))]);
    assert_eq!(found("(//cell)[1]").targets, vec![Some(Target::Text { story: 30, start: 20, end: 22 })]);
    assert_eq!(found("//row[1]").targets, vec![None]);
    assert!(!at("//table").words.contains("does not hold these yet"));
}

#[test]
fn a_row_no_cell_of_its_own_starts_in_stands_nowhere() {
    let mut n = Nodes::new();
    n.story("31").open("paragraph", 0, 1).attr("style", "P").row("o", "table", 0, 1, "600").attr("rows", "2").attr("columns", "1");
    n.open("column", 10, 12).attr("n", "1").close();
    n.open("row", 10, 12).attr("n", "1").attr("type", "body");
    n.open("cell", 10, 12).attr("row", "1").attr("column", "1").attr("rowspan", "2").attr("colspan", "1");
    n.paragraph(10, "P", "AB").close().close();
    n.row("n", "row", 0, 0, "").attr("n", "2").attr("type", "body").close();
    n.close().close();
    let tables = vec![table("stories", &["id", "length"], &[&["31", "2"]]), n.table()];
    let a = ask("t.indd", &tables, "//row[2]", 50, 20_000).unwrap();
    assert_eq!(a.nodes, 1, "{}", a.words);
    assert!(a.words.contains("stands nowhere in the text"), "{}", a.words);
    assert!(a.words.contains("tables.itemByID(600).rows[1]"), "{}", a.words);
}

#[test]
fn a_footnote_stands_where_its_reference_does() {
    let mut n = Nodes::new();
    n.story("40").open("paragraph", 0, 10).attr("style", "P").text(0, "Body");
    // (its text: the thread after the story's own - the footnote's number marker no text of its own)
    n.open("footnote", 20, 25).paragraph(20, "FN", "\u{4}\tSee").close();
    n.text(5, " text").close();
    n.paragraph(11, "P", "More");
    n.open("paragraph", 16, 18).attr("style", "P").text(16, "X");
    n.open("footnote", 26, 29).paragraph(26, "FN", "\u{4}\t2").close().close();
    let tables = vec![table("stories", &["id", "length"], &[&["40", "18"]]), n.table()];
    let at = |expression: &str| ask("t.indd", &tables, expression, 50, 20_000).unwrap_or_else(|why| panic!("{expression}: {why}"));
    assert_eq!(at("count(//footnote)").values, vec!["2"]);
    assert_eq!(at("normalize-space((//footnote)[1])").values, vec!["See"]);
    // (the text round a reference: two text nodes; the paragraph's own text leaves the footnote's out)
    assert_eq!(at("count(//story/paragraph[1]/text())").values, vec!["2"]);
    assert!(at("//story/paragraph[1]").words.contains("story 40 [0, 10) \"Body text\""));
    // (the DOM reaches a footnote by its index in the story, and its text through it)
    let a = at("(//footnote)[2]/paragraph");
    assert!(a.words.contains("stories.itemByID(40).footnotes[1].texts[0].characters.itemByRange(0, 2)"), "{}", a.words);
    let a = at("(//footnote)[2]/paragraph/text()");
    assert!(a.words.contains("story 40 [27, 29) \"\\t2\" - stories.itemByID(40).footnotes[1].texts[0].characters.itemByRange(1, 2)"), "{}", a.words);
    assert!(at("(//footnote)[1]").words.contains("- stories.itemByID(40).footnotes[0]"), "{}", at("(//footnote)[1]").words);
    // (a paragraph whose text has a footnote in it: what one asks of footnotes)
    assert_eq!(at("count(//paragraph[footnote])").values, vec!["2"]);
}

#[test]
fn rubies_and_what_a_run_is_set_in() {
    let mut n = Nodes::new();
    n.story("50").open("paragraph", 0, 4).attr("style", "P").attr("overridden", "true");
    n.open("ruby", 0, 2).attr("reading", "かんじ");
    n.open("run", 0, 2).attr("font", "F").attr("underline", "true").text(0, "漢字").close().close();
    n.open("run", 2, 4).attr("font", "F").attr("position", "superscript").attr("overridden", "true").text(2, "です").close().close();
    let tables = vec![table("stories", &["id", "length"], &[&["50", "5"]]), n.table()];
    let at = |expression: &str| ask("t.indd", &tables, expression, 50, 20_000).unwrap_or_else(|why| panic!("{expression}: {why}"));
    assert_eq!(at("string(//ruby/@reading)").values, vec!["かんじ"]);
    assert_eq!(at("string(//ruby)").values, vec!["漢字"]);
    // (with no run asked, a run's text is its parent's)
    assert_eq!(at("count(//paragraph/text())").values, vec!["1"]);
    assert_eq!(at("(count(//run[@underline]), count(//run[@position = 'superscript']), count(//run[@overridden]))").values, vec!["1", "1", "1"]);
    assert_eq!(at("count(//paragraph[@overridden])").values, vec!["1"]);
    // (a run's attribute asked of a paragraph is told where it stands)
    assert!(at("//paragraph[@underline]").words.contains("@underline stand on run elements"));
}


#[test]
fn an_attribute_its_element_never_carries_is_said() {
    assert_eq!(step_attributes("//item[@page = '1']"), vec![("item".to_owned(), "page".to_owned())]);
    assert_eq!(step_attributes("//item[not(@page)]"), vec![("item".to_owned(), "page".to_owned())]);
    // (another step's attribute: a path's, an inner predicate's)
    assert!(step_attributes("//item[parent::page/@name = '1']").is_empty());
    assert_eq!(step_attributes("//page[item[@label = 'x']]"), vec![("item".to_owned(), "label".to_owned())]);
    assert!(step_attributes("//item[contains(., '[@x]')]").is_empty());
    let (element, attributes) = head_attributes("item @id=\"5\" @label=\"a \\\" @b=\\\"\" @class=\"Rectangle\"");
    assert_eq!(element, "item");
    assert_eq!(attributes, vec!["id", "label", "class"]);
    let shown = |head: &str| Shown { head: head.to_owned(), at: String::new(), path: String::new(), target: None };
    let tree = [shown("page @name=\"1\""), shown("item @id=\"5\" @class=\"Rectangle\""), shown("paragraph @page=\"1\"")];
    let notes = attribute_notes("//item[@page = '1']", &tree);
    assert_eq!(notes.len(), 1, "{notes:?}");
    assert!(notes[0].starts_with("the tree has no item with @page"), "{}", notes[0]);
    assert!(notes[0].contains("item carries @id, @class"), "{}", notes[0]);
    assert!(notes[0].contains("@page stands on paragraph"), "{}", notes[0]);
    assert!(notes[0].contains("//page[@name = '1']//item"), "{}", notes[0]);
    assert!(attribute_notes("//item[@class = 'Rectangle']", &tree).is_empty());
    assert!(attribute_notes("//story[@page = '1']", &tree).is_empty(), "no story in the tree: nothing said");
}
