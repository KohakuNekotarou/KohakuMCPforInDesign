//! The document index's tables: what a table reads (its objects, steps from the document; its columns, a name and a path
//! each), read from what a caller writes, the default tables, and the SQL that says what changed in a table. What and why
//! is in the plug-in's KIDMCPIndexSchema.h; this is the C++ the plug-in had until 2026-11-24, moved line for line - the
//! same tables, the same statements, the same words.
//!
//! What a caller writes is bytes; a name is ASCII letters, digits and "_" or it is refused. No unsafe code, no other
//! crate.

#![forbid(unsafe_code)]

use std::collections::BTreeSet;

/// One step of a column's path.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Step {
    /// A property's DOM name, or "class", or "length".
    pub name: Vec<u8>,
    /// "[n]" follows it.
    pub has_index: bool,
    /// n; below 0 counts from the end.
    pub index: i32,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Column {
    /// Its name in SQL.
    pub name: Vec<u8>,
    /// As written.
    pub path: Vec<u8>,
    pub steps: Vec<Step>,
    /// "#": the row's position under its parent.
    pub position: bool,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Table {
    pub name: Vec<u8>,
    /// As written: "stories/paragraphs".
    pub objects: Vec<u8>,
    pub object_steps: Vec<Vec<u8>>,
    /// The names of its key columns.
    pub key: Vec<Vec<u8>>,
    pub columns: Vec<Column>,
    pub custom: bool,
}

/// The default tables as the design writes them: name, objects, key, columns.
const DEFAULTS: [(&str, &str, &str, &str); 17] = [
    ("pages", "pages", "id", "id, name, offset=documentOffset, side, spread=parent.id, master=appliedMaster.name, top=bounds[0], left=bounds[1], bottom=bounds[2], right=bounds[3]"),
    (
        "items",
        "allPageItems",
        "id",
        "id, class, name, label, page=parentPage.name, page_offset=parentPage.documentOffset, spread_class=parentPage.parent.class, layer=itemLayer.name, \
         parent=parent.id, parent_class=parent.class, top=geometricBounds[0], left=geometricBounds[1], bottom=geometricBounds[2], right=geometricBounds[3], \
         visible, locked, style=appliedObjectStyle.name, fill=fillColor.name, stroke=strokeColor.name, stroke_weight=strokeWeight, rotation=rotationAngle, \
         story=parentStory.id, overflows, link=itemLink.name, link_status=itemLink.status, content_type=contentType, page_id=parentPage.id",
    ),
    ("stories", "stories", "id", "id, length, overflows, frames=textContainers.length, first_frame=textContainers[0].id, kind=storyType, contents"),
    // A STORY'S PARAGRAPHS AND RUNS ARE ITS BODY'S, ITS TABLES' CELLS' AND ITS FOOTNOTES' (2026-12-21, the benchmark: a
    //  story's paragraphs in the DOM leave out the text in its cells and footnotes, so "group by style" left a table's and a
    //  footnote's styles out, and the caller said no other style was used). What holds a row: part (Story, Cell or Footnote),
    //  part_id its id, part_of the id of what holds that (a cell's table); start is the place in that part.
    (
        "paragraphs",
        "stories/paragraphs + stories/tables/cells/paragraphs + stories/tables/cells/tables/cells/paragraphs + stories/footnotes/paragraphs",
        "story, part, part_of, part_id, n",
        "story=parentStory.id, part=parent.class, part_of=parent.parent.id, part_id=parent.id, n=#, start=index, length, \
         style=appliedParagraphStyle.name, page=parentTextFrames[0].parentPage.name, page_offset=parentTextFrames[0].parentPage.documentOffset, contents",
    ),
    (
        "runs",
        "stories/textStyleRanges + stories/tables/cells/textStyleRanges + stories/tables/cells/tables/cells/textStyleRanges + stories/footnotes/textStyleRanges",
        "story, part, part_of, part_id, n",
        "story=parentStory.id, part=parent.class, part_of=parent.parent.id, part_id=parent.id, n=#, start=index, length, \
         font=appliedFont.fontFamily, font_style=fontStyle, size=pointSize, char_style=appliedCharacterStyle.name, \
         para_style=appliedParagraphStyle.name, fill=fillColor.name, contents",
    ),
    (
        "paragraph_styles",
        "allParagraphStyles",
        "id",
        "id, name, style_group=parent.name, based_on=basedOn.name, font=appliedFont.fontFamily, font_style=fontStyle, size=pointSize, next=nextStyle.name",
    ),
    ("character_styles", "allCharacterStyles", "id", "id, name, style_group=parent.name, based_on=basedOn.name, font=appliedFont.fontFamily, font_style=fontStyle, size=pointSize"),
    ("object_styles", "allObjectStyles", "id", "id, name, style_group=parent.name, based_on=basedOn.name"),
    ("fonts", "fonts", "name", "name, family=fontFamily, style=fontStyleName, status, type=fontType, location"),
    ("links", "links", "id", "id, name, status, path=filePath, item=parent.id, item_class=parent.class, page=parent.parentPage.name"),
    (
        "tables",
        "stories/tables",
        "id",
        "id, parent=parent.id, parent_class=parent.class, body_rows=bodyRowCount, header_rows=headerRowCount, footer_rows=footerRowCount, \
         columns=columnCount, style=appliedTableStyle.name",
    ),
    ("swatches", "swatches", "name", "id, name, class, model, space, value=colorValue"),
    ("layers", "layers", "id", "id, name, visible, locked, printable"),
    // what the reading order needs of a text frame: its place in its story, its columns, whether its story runs vertically
    // (kesVertical, 1 or 0 - storyPreferences.storyOrientation is in a Japanese InDesign's DOM alone; an English one read null)
    (
        "text_frames",
        "stories/textContainers",
        "story, n",
        "story=parentStory.id, n=#, id, class, columns=textFramePreferences.textColumnCount, vertical=parentStory.kesVertical",
    ),
    ("article_members", "articles/articleMembers", "article, n", "article=parent.id, n=#, item=itemRef.id"),
    // the parent pages: their pages' boxes, and the parent each is of (the pages table holds the document's alone)
    (
        "master_pages",
        "masterSpreads/pages",
        "id",
        "id, name, spread=parent.id, master_name=parent.name, based_on=appliedMaster.name, top=bounds[0], left=bounds[1], bottom=bounds[2], \
         right=bounds[3]",
    ),
    // the pictures placed: their links, their resolution on the page and their own, their colour space
    (
        "images",
        "allGraphics",
        "id",
        "id, class, item=parent.id, link=itemLink.name, link_status=itemLink.status, ppi_x=effectivePpi[0], ppi_y=effectivePpi[1], \
         actual_ppi_x=actualPpi[0], actual_ppi_y=actualPpi[1], space",
    ),
];

/// C's isspace for a byte, in the "C" locale.
fn is_space(c: u8) -> bool {
    c == b' ' || (0x09..=0x0D).contains(&c)
}

fn trim(s: &[u8]) -> &[u8] {
    let mut b = 0;
    let mut e = s.len();
    while b < e && is_space(s[b]) {
        b += 1;
    }
    while e > b && is_space(s[e - 1]) {
        e -= 1;
    }
    &s[b..e]
}

/// The pieces between `by`, each trimmed.
fn split(s: &[u8], by: u8) -> Vec<&[u8]> {
    s.split(|&c| c == by).map(trim).collect()
}

fn is_word_start(c: u8) -> bool {
    c.is_ascii_alphabetic() || c == b'_'
}

fn is_word_part(c: u8) -> bool {
    c.is_ascii_alphanumeric() || c == b'_'
}

/// A letter or "_" first, then letters, digits or "_"; at most 64.
fn is_word(s: &[u8]) -> bool {
    !s.is_empty() && s.len() <= 64 && is_word_start(s[0]) && s[1..].iter().all(|&c| is_word_part(c))
}

fn said(parts: &[&[u8]]) -> Vec<u8> {
    parts.concat()
}

/// A name as SQL takes it between double quotes.
pub fn quoted(name: &[u8]) -> Vec<u8> {
    let mut out = vec![b'"'];
    for &c in name {
        if c == b'"' {
            out.push(b'"');
        }
        out.push(c);
    }
    out.push(b'"');
    out
}

/// A string literal in SQL.
fn literal(s: &[u8]) -> Vec<u8> {
    let mut out = vec![b'\''];
    for &c in s {
        if c == b'\'' {
            out.push(b'\'');
        }
        out.push(c);
    }
    out.push(b'\'');
    out
}

/// A column as a caller writes it: "path", or "name=path"; "#" for the row's position.
pub fn parse_column(text: &[u8]) -> Result<Column, Vec<u8>> {
    let t = trim(text);
    if t.is_empty() {
        return Err(b"an empty column".to_vec());
    }
    let mut name: &[u8] = &[];
    let mut path = t;
    if let Some(eq) = t.iter().position(|&c| c == b'=') {
        if t[eq + 1..].contains(&b'=') {
            return Err(said(&[b"\"", t, b"\": one = at most - name=path"]));
        }
        name = trim(&t[..eq]);
        path = trim(&t[eq + 1..]);
        if name.is_empty() || path.is_empty() {
            return Err(said(&[b"\"", t, b"\": a name and a path on either side of the = - name=path"]));
        }
        if !is_word(name) {
            return Err(said(&[b"\"", name, b"\": a column's name is a letter or _ and then letters, digits or _"]));
        }
    }
    let mut out = Column { path: path.to_vec(), ..Column::default() };
    if path == b"#" {
        out.position = true;
        out.name = if name.is_empty() { b"n".to_vec() } else { name.to_vec() };
        return Ok(out);
    }
    let mut derived: Vec<u8> = Vec::new();
    let mut i = 0;
    loop {
        if i >= path.len() || !is_word_start(path[i]) {
            return Err(said(&[b"\"", path, b"\": each step is a property's name (a letter first), steps separated by ."]));
        }
        let begin = i;
        while i < path.len() && is_word_part(path[i]) {
            i += 1;
        }
        let mut step = Step { name: path[begin..i].to_vec(), ..Step::default() };
        if !derived.is_empty() {
            derived.push(b'_');
        }
        derived.extend_from_slice(&step.name);
        if i < path.len() && path[i] == b'[' {
            i += 1;
            let negative = i < path.len() && path[i] == b'-';
            if negative {
                i += 1;
            }
            let digits = i;
            while i < path.len() && path[i].is_ascii_digit() {
                i += 1;
            }
            if i == digits || i - digits > 6 || i >= path.len() || path[i] != b']' {
                return Err(said(&[b"\"", path, b"\": [n] takes a whole number - [0], [-1]"]));
            }
            let n = &path[digits..i];
            // Six digits at most: a number an int holds.
            let value = n.iter().fold(0i32, |value, &d| value * 10 + i32::from(d - b'0'));
            step.has_index = true;
            step.index = if negative { -value } else { value };
            derived.push(b'_');
            if negative {
                derived.push(b'm');
            }
            derived.extend_from_slice(n);
            i += 1;
        }
        out.steps.push(step);
        if i == path.len() {
            break;
        }
        if path[i] != b'.' || i + 1 == path.len() {
            return Err(said(&[b"\"", path, b"\": steps are separated by . - parentPage.name"]));
        }
        i += 1;
    }
    out.name = if name.is_empty() { derived } else { name.to_vec() };
    if !is_word(&out.name) {
        return Err(said(&[b"\"", &out.path, b"\": its name \"", &out.name, b"\" is longer than 64 - name it (name=path)"]));
    }
    Ok(out)
}

/// What stands between two paths of one table's objects: a step no property can be named.
pub const UNION: &[u8] = b"+";

/// A table's objects as a caller writes them: steps from the document, "/" between two; several such paths, "+" between two,
/// read one after another into the one table (UNION stands between them in what this answers).
pub fn parse_objects(text: &[u8]) -> Result<Vec<Vec<u8>>, Vec<u8>> {
    let t = trim(text);
    if t.is_empty() {
        return Err(b"no objects: steps from the document, as allPageItems or stories/paragraphs".to_vec());
    }
    let mut out: Vec<Vec<u8>> = Vec::new();
    for path in split(t, b'+') {
        let path = trim(path);
        let parts = split(path, b'/');
        if path.is_empty() || parts.iter().any(|part| !is_word(trim(part))) {
            return Err(said(&[b"\"", t, b"\": each step is a property or a collection by its name (a letter first), steps separated by /, \
                                 and paths by +"]));
        }
        if !out.is_empty() {
            out.push(UNION.to_vec());
        }
        out.extend(parts.into_iter().map(|part| trim(part).to_vec()));
    }
    Ok(out)
}

/// A table's name: a letter or "_" and then letters, digits or "_", at most 64; not meta, before, main, temp, sqlite_...
pub fn is_table_name(name: &[u8]) -> Result<(), Vec<u8>> {
    if !is_word(name) {
        return Err(said(&[b"\"", name, b"\": a table's name is a letter or _ and then letters, digits or _ (at most 64)"]));
    }
    let lower = name.to_ascii_lowercase();
    if lower == b"meta" || lower == b"before" || lower == b"main" || lower == b"temp" || lower.starts_with(b"sqlite_") {
        return Err(said(&[b"\"", name, b"\" is the index's own (meta, before, main, temp, sqlite_...)"]));
    }
    Ok(())
}

/// A table a caller defines: the key is its first column.
pub fn make_table(name: &[u8], objects: &[u8], columns: &[&[u8]]) -> Result<Table, Vec<u8>> {
    is_table_name(name)?;
    let object_steps = parse_objects(objects)?;
    if columns.is_empty() {
        return Err(b"a table needs a column".to_vec());
    }
    let mut seen = BTreeSet::new();
    let mut read = Vec::with_capacity(columns.len());
    for text in columns {
        let c = parse_column(text)?;
        if !seen.insert(c.name.to_ascii_lowercase()) {
            return Err(said(&[b"the column \"", &c.name, b"\" is there twice"]));
        }
        read.push(c);
    }
    let key = vec![read[0].name.clone()];
    Ok(Table { name: name.to_vec(), objects: trim(objects).to_vec(), object_steps, key, columns: read, custom: true })
}

/// The default tables, in the design's order.
pub fn defaults() -> Vec<Table> {
    let mut tables = Vec::new();
    for (name, objects, key, columns) in DEFAULTS {
        // (The tests say which does not read, and why.)
        if let Ok(mut t) = make_table(name.as_bytes(), objects.as_bytes(), &split(columns.as_bytes(), b',')) {
            t.custom = false;
            t.key = split(key.as_bytes(), b',').into_iter().map(<[u8]>::to_vec).collect();
            tables.push(t);
        }
    }
    tables
}

/// A row's key as text: its key columns, "/" between two.
fn key_text(key: &[&[u8]], alias: &str) -> Vec<u8> {
    let mut out = Vec::new();
    for (i, k) in key.iter().enumerate() {
        if i > 0 {
            out.extend_from_slice(b" || '/' || ");
        }
        out.extend_from_slice(&said(&[b"coalesce(cast(", alias.as_bytes(), b".", &quoted(k), b" as text), 'null')"]));
    }
    out
}

/// The two rows have the same key: b.k IS m.k for each.
fn same_key(key: &[&[u8]]) -> Vec<u8> {
    let mut out = Vec::new();
    for (i, k) in key.iter().enumerate() {
        if i > 0 {
            out.extend_from_slice(b" and ");
        }
        let k = quoted(k);
        out.extend_from_slice(&said(&[b"b.", &k, b" is m.", &k]));
    }
    out
}

/// The statements that put a table's differences into meta.changes (tbl, key, col, before, now) - from before.<table> to
/// main.<table>: the rows added and removed ("(added)" / "(removed)" in col), and each other column whose value is not
/// the same (IS NOT). The table's old differences go first. `key` and `columns` are the names of its key columns and of
/// all its columns.
pub fn changes_sql(name: &[u8], key: &[&[u8]], columns: &[&[u8]]) -> Vec<Vec<u8>> {
    let tbl = literal(name);
    let now = said(&[b"main.", &quoted(name)]);
    let was = said(&[b"before.", &quoted(name)]);
    let into = said(&[b"insert into meta.changes (tbl, key, col, before, now) select ", &tbl, b", "]);
    let same = same_key(key);
    let mut out = vec![
        said(&[b"delete from meta.changes where tbl = ", &tbl]),
        said(&[&into, &key_text(key, "m"), b", '(added)', null, null from ", &now, b" m where not exists (select 1 from ", &was, b" b where ", &same, b")"]),
        said(&[&into, &key_text(key, "b"), b", '(removed)', null, null from ", &was, b" b where not exists (select 1 from ", &now, b" m where ", &same, b")"]),
    ];
    for column in columns {
        if key.contains(column) {
            continue;
        }
        let c = quoted(column);
        out.push(said(&[&into, &key_text(key, "m"), b", ", &literal(column), b", b.", &c, b", m.", &c, b" from ", &now, b" m join ", &was, b" b on ", &same, b" where m.", &c, b" is not b.", &c]));
    }
    out
}

/// The statement that keeps a table as it is now as before.<table>.
pub fn keep_as_before_sql(name: &[u8]) -> Vec<u8> {
    let q = quoted(name);
    said(&[b"drop table if exists before.", &q, b"; create table before.", &q, b" as select * from main.", &q])
}

#[cfg(test)]
mod tests {
    use super::*;

    fn why<T: std::fmt::Debug>(r: Result<T, Vec<u8>>) -> String {
        String::from_utf8(r.unwrap_err()).unwrap()
    }

    #[test]
    fn objects_joined_by_plus_are_read_one_after_another() {
        let steps = parse_objects(b" stories/paragraphs + stories/footnotes/paragraphs ").unwrap();
        let words: Vec<&[u8]> = steps.iter().map(|s| s.as_slice()).collect();
        assert_eq!(words, vec![&b"stories"[..], b"paragraphs", UNION, b"stories", b"footnotes", b"paragraphs"]);
        assert!(parse_objects(b"stories/paragraphs + ").is_err());
        assert!(parse_objects(b"stories/para graphs").is_err());
    }

    #[test]
    fn the_reading_tables_are_among_the_defaults() {
        let tables = defaults();
        let names = |name: &str| {
            let t = tables.iter().find(|t| t.name == name.as_bytes()).unwrap_or_else(|| panic!("no table {name}"));
            let key: Vec<String> = t.key.iter().map(|k| String::from_utf8_lossy(k).into_owned()).collect();
            let columns: Vec<String> = t.columns.iter().map(|c| String::from_utf8_lossy(&c.name).into_owned()).collect();
            (String::from_utf8_lossy(&t.objects).into_owned(), key.join(","), columns.join(","))
        };
        assert_eq!(
            names("text_frames"),
            ("stories/textContainers".to_owned(), "story,n".to_owned(), "story,n,id,class,columns,vertical".to_owned())
        );
        assert_eq!(names("article_members"), ("articles/articleMembers".to_owned(), "article,n".to_owned(), "article,n,item".to_owned()));
    }

    #[test]
    fn the_defaults_all_read() {
        let tables = defaults();
        assert_eq!(tables.len(), DEFAULTS.len());
        assert_eq!(tables[3].key, vec![b"story".to_vec(), b"part".to_vec(), b"part_of".to_vec(), b"part_id".to_vec(), b"n".to_vec()]);
        assert!(tables[3].columns[4].position && tables[3].columns[4].name == b"n");
        assert_eq!(tables[3].object_steps.iter().filter(|s| s.as_slice() == UNION).count(), 3);
        assert_eq!(tables[1].columns[10].steps, vec![Step { name: b"geometricBounds".to_vec(), has_index: true, index: 0 }]);
        assert!(tables.iter().all(|t| !t.custom));
    }

    #[test]
    fn columns() {
        let c = parse_column(b" last = textContainers[-1].id ").unwrap();
        assert_eq!((c.name.as_slice(), c.path.as_slice(), c.steps.len(), c.steps[0].index), (&b"last"[..], &b"textContainers[-1].id"[..], 2, -1));
        assert_eq!(parse_column(b"textContainers[-1].id").unwrap().name, b"textContainers_m1_id");
        assert_eq!(parse_column(b"#").unwrap().name, b"n");
        assert_eq!(why(parse_column(b"  ")), "an empty column");
        assert_eq!(why(parse_column(b"a=b=c")), "\"a=b=c\": one = at most - name=path");
        assert_eq!(why(parse_column(b"1a=b")), "\"1a\": a column's name is a letter or _ and then letters, digits or _");
        assert_eq!(why(parse_column(b"a.")), "\"a.\": steps are separated by . - parentPage.name");
        assert_eq!(why(parse_column(b"a[1234567]")), "\"a[1234567]\": [n] takes a whole number - [0], [-1]");
        assert!(why(parse_column(&b"a".repeat(65))).ends_with("is longer than 64 - name it (name=path)"));
    }

    #[test]
    fn tables_and_their_sql() {
        let t = make_table(b"mine", b" stories / paragraphs ", &[b"story=parentStory.id", b"n=#", b"contents"]).unwrap();
        assert_eq!((t.objects.as_slice(), t.object_steps.len(), t.key.len(), t.custom), (&b"stories / paragraphs"[..], 2, 1, true));
        assert_eq!(why(make_table(b"meta", b"stories", &[b"id"])), "\"meta\" is the index's own (meta, before, main, temp, sqlite_...)");
        assert_eq!(why(make_table(b"t", b"stories", &[b"id", b"ID"])), "the column \"ID\" is there twice");
        assert_eq!(why(make_table(b"t", b"stories", &[])), "a table needs a column");
        let sql = changes_sql(b"t'x", &[b"a", b"b\"c"], &[b"a", b"b\"c", b"d"]);
        assert_eq!(sql.len(), 4);
        assert_eq!(sql[0], b"delete from meta.changes where tbl = 't''x'");
        assert_eq!(
            String::from_utf8(sql[3].clone()).unwrap(),
            "insert into meta.changes (tbl, key, col, before, now) select 't''x', coalesce(cast(m.\"a\" as text), 'null') || '/' || coalesce(cast(m.\"b\"\"c\" as text), 'null'), 'd', b.\"d\", m.\"d\" from main.\"t'x\" m join before.\"t'x\" b on b.\"a\" is m.\"a\" and b.\"b\"\"c\" is m.\"b\"\"c\" where m.\"d\" is not b.\"d\""
        );
        assert_eq!(keep_as_before_sql(b"t"), b"drop table if exists before.\"t\"; create table before.\"t\" as select * from main.\"t\"");
    }
}
