//! What an answer need not say again.
//!
//! An answer of a tool is read by a model, and every character of it is read again with each later call of the session.
//! Three things in it are waste, and only these are taken out here:
//!
//! - **An explanation said before.** The code that writes an answer wraps what explains - how to go on, what a line
//!   means, where a switch is - in a span; a fact is never wrapped. A span is said in full the first time a caller meets
//!   it, and in its brief form (often nothing) after that, until the caller has made RESAY more calls - a long session
//!   forgets, and so does a client whose context was summed up. Nothing outside a span is touched: a fact left out would
//!   be read as a fact that is not so.
//! - **One thing named two ways.** The reports name an object by its Self in the snippet and by the id a script reads,
//!   "u103 (id 259)": one_id leaves the id a script reads.
//! - **One change told under several names.** same_changes puts the properties that changed from the same value to
//!   the same value on one line, when that line is the shorter one.
//!
//! A span is written with four marks the caller chooses (strings that occur nowhere else in an answer - the plug-in makes
//! them anew each time it starts, so no document's text can hold one):
//!
//! ~~~text
//! OPEN full CLOSE                 said the first time, nothing after
//! OPEN full ALT brief CLOSE       said in full the first time, in brief after
//! OPEN name KEY full ... CLOSE    known by the name instead of by its full text (a text that varies, one explanation)
//! ~~~
//!
//! Two names are kept for spans of another kind:
//!
//! ~~~text
//! OPEN ! KEY full ALT brief CLOSE   full only for a caller told everything; any other reads the brief form each time
//! OPEN ~ KEY lines CLOSE            lines alike but for one number are said to a caller on one line (fold_runs)
//! ~~~
//!
//! The first is for what a model cannot use (a class id in hexadecimal, a count of nought) and a test still reads; the
//! second for a list this plug-in wrote itself - never for a document's text or a table's rows, which are not wrapped.
//!
//! A span may hold spans. A mark out of place is dropped and a span the text ends in is closed there (an answer cut short
//! still reads), so Memory::trim and plain answer for any text.
//!
//! Where a span went and left its line empty, the line goes with it; where it left blanks at a line's end, they go.

#![forbid(unsafe_code)]

use std::collections::HashMap;

/// A span said in full is said in full again once its caller has made this many more calls.
pub const RESAY: u64 = 40;

/// The most callers remembered; the one unheard of for longest is forgotten first.
const MOST_CALLERS: usize = 32;

/// A caller's spans are looked through for the ones no longer worth remembering once they are more than this many.
const MOST_SPANS: usize = 2048;

/// The deepest a span may stand in spans; a span opened deeper is read as text.
const DEEPEST: usize = 8;

/// The name of a span a caller is never told in full: it reads the brief form each time.
pub const NOT_TO_A_CALLER: &str = "!";

/// The name of a span whose lines, alike but for one number, are said to a caller on one line.
pub const LINES_ALIKE: &str = "~";

/// The four marks of a span. Each must be non-empty and none may be the beginning of another.
#[derive(Clone, Copy, Debug)]
pub struct Marks<'a> {
    pub open: &'a str,
    pub key: &'a str,
    pub alt: &'a str,
    pub close: &'a str,
}

impl Marks<'_> {
    fn usable(&self) -> bool {
        let all = [self.open, self.key, self.alt, self.close];
        all.iter().all(|m| !m.is_empty()) && all.iter().enumerate().all(|(i, a)| all.iter().enumerate().all(|(j, b)| i == j || !b.starts_with(a)))
    }

    fn any_in(&self, text: &str) -> bool {
        text.contains(self.open) || text.contains(self.key) || text.contains(self.alt) || text.contains(self.close)
    }
}

/// How an answer is to be said.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Say {
    /// Each span in full the first time, in brief after.
    Once,
    /// Every span in full, and nothing remembered: a test reads the same words whatever was said before.
    All,
}

/// One answer, said.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Said {
    pub text: String,
    /// The spans said in full.
    pub full: usize,
    /// The spans said in brief.
    pub brief: usize,
    /// How many bytes shorter the text is than it would have been with every span in full and no line folded.
    pub saved: usize,
    /// The spans a caller is never told in full, said in brief.
    pub quiet: usize,
    /// The lines that went into the line before them.
    pub folded: usize,
}

#[derive(Debug)]
enum Piece<'a> {
    Text(&'a str),
    Span { known_by: &'a str, kind: Kind, full: Vec<Piece<'a>>, brief: Vec<Piece<'a>> },
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Kind {
    /// In full the first time, in brief after.
    Once,
    /// In brief to a caller, each time.
    Quiet,
    /// In full, the lines alike folded for a caller.
    Alike,
}

const OPEN: u8 = 0;
const KEY: u8 = 1;
const ALT: u8 = 2;
const CLOSE: u8 = 3;

/// Which mark stands first in the text from at on: where, which, how long.
fn next_mark(text: &str, at: usize, marks: &Marks<'_>) -> Option<(usize, u8, usize)> {
    let rest = &text[at..];
    let mut best: Option<(usize, u8, usize)> = None;
    for (kind, mark) in [(OPEN, marks.open), (KEY, marks.key), (ALT, marks.alt), (CLOSE, marks.close)] {
        if let Some(found) = rest.find(mark)
            && best.is_none_or(|b| at + found < b.0)
        {
            best = Some((at + found, kind, mark.len()));
        }
    }
    best
}

/// What was read up to the close of the span it stands in, or to the text's end.
struct Read<'a> {
    full: Vec<Piece<'a>>,
    brief: Vec<Piece<'a>>,
    name: Option<&'a str>,
    /// Where the full form's own text begins and ends: what a span without a name is known by.
    full_from: usize,
    full_to: usize,
    /// Where reading goes on.
    next: usize,
}

fn read<'a>(text: &'a str, from: usize, marks: &Marks<'_>, depth: usize) -> Read<'a> {
    let inside = depth > 0;
    let mut at = from;
    let mut out = Read { full: Vec::new(), brief: Vec::new(), name: None, full_from: from, full_to: text.len(), next: text.len() };
    let mut in_brief = false;
    loop {
        let Some((found, kind, len)) = next_mark(text, at, marks) else {
            if at < text.len() {
                push(&mut out, in_brief, Piece::Text(&text[at..]));
            }
            return out; // the text ended in the span: closed here
        };
        if found > at {
            push(&mut out, in_brief, Piece::Text(&text[at..found]));
        }
        at = found + len;
        match kind {
            OPEN => {
                if depth >= DEEPEST {
                    continue; // read as text: the mark dropped
                }
                let span = read(text, at, marks, depth + 1);
                at = span.next;
                let known_by = span.name.unwrap_or(&text[span.full_from..span.full_to]);
                let kind = match span.name {
                    Some(NOT_TO_A_CALLER) => Kind::Quiet,
                    Some(LINES_ALIKE) => Kind::Alike,
                    _ => Kind::Once,
                };
                push(&mut out, in_brief, Piece::Span { known_by, kind, full: span.full, brief: span.brief });
            }
            KEY => {
                // what stood before it in this span - one text, nothing else - is the span's name
                if inside
                    && !in_brief
                    && out.name.is_none()
                    && out.full.len() == 1
                    && let Some(Piece::Text(name)) = out.full.first()
                {
                    out.name = Some(name);
                    out.full.clear();
                    out.full_from = at;
                }
            }
            ALT => {
                if inside && !in_brief {
                    in_brief = true;
                    out.full_to = found;
                }
            }
            _ => {
                if inside {
                    if !in_brief {
                        out.full_to = found;
                    }
                    out.next = at;
                    return out;
                }
            }
        }
    }
}

fn push<'a>(out: &mut Read<'a>, in_brief: bool, piece: Piece<'a>) {
    if in_brief { out.brief.push(piece) } else { out.full.push(piece) }
}

/// FNV-1a over the bytes.
fn hash(text: &str) -> u64 {
    let mut hash: u64 = 0xcbf2_9ce4_8422_2325;
    for byte in text.as_bytes() {
        hash ^= u64::from(*byte);
        hash = hash.wrapping_mul(0x0000_0100_0000_01b3);
    }
    hash
}

/// What is written out, the lines a span left empty taken out as they end.
struct Writer {
    text: String,
    /// Where the line being written begins.
    line: usize,
    /// A span was said in brief on this line.
    touched: bool,
    /// The line before this one was taken out, and before that stood a blank line (or nothing).
    after_gap: bool,
}

impl Writer {
    fn new() -> Writer {
        Writer { text: String::new(), line: 0, touched: false, after_gap: false }
    }

    fn write(&mut self, piece: &str) {
        let mut rest = piece;
        while let Some(end) = rest.find('\n') {
            self.text.push_str(&rest[..end]);
            self.end_line(true);
            rest = &rest[end + 1..];
        }
        self.text.push_str(rest);
    }

    fn end_line(&mut self, with_feed: bool) {
        if self.touched {
            let kept = self.text[self.line..].trim_end_matches([' ', '\t']).len();
            self.text.truncate(self.line + kept);
            self.touched = false;
            if kept == 0 {
                // the line goes with what stood on it
                self.after_gap = self.line == 0 || self.text[..self.line].ends_with("\n\n");
                return;
            }
        } else if self.after_gap && self.text.len() == self.line && with_feed {
            // a blank line after a line taken out that had a blank line before it: one of the two is enough
            self.after_gap = false;
            return;
        }
        if with_feed {
            self.text.push('\n');
        }
        self.line = self.text.len();
        self.after_gap = false;
    }

    fn done(mut self) -> String {
        self.end_line(false);
        self.text
    }
}

/// What each caller was told, and when.
#[derive(Debug, Default)]
pub struct Memory {
    callers: HashMap<u64, Caller>,
    tick: u64,
}

#[derive(Debug, Default)]
struct Caller {
    calls: u64,
    heard: u64,
    /// A span, and the caller's call it was last said in full at.
    said: HashMap<u64, u64>,
}

impl Memory {
    pub fn new() -> Memory {
        Memory::default()
    }

    /// The answer as this caller is to read it: no mark left in it.
    pub fn trim(&mut self, caller: u64, text: &str, marks: &Marks<'_>, say: Say) -> Said {
        let mut said = Said::default();
        if !marks.usable() {
            said.text = text.to_string();
            return said;
        }
        let mut nobody = Caller::default();
        let memory: &mut Caller = if say == Say::Once {
            let one = self.caller(caller);
            one.calls += 1;
            one
        } else {
            &mut nobody
        };
        if !marks.any_in(text) {
            said.text = text.to_string(); // no span: nothing to say differently - the call is counted all the same
            return said;
        }
        let pieces = read(text, 0, marks, 0).full;
        let mut writer = Writer::new();
        say_pieces(&pieces, memory, say, &mut writer, &mut said);
        said.text = writer.done();
        said
    }

    /// Everything said to this caller is forgotten: its next answers say each span in full again.
    pub fn forget(&mut self, caller: u64) {
        self.callers.remove(&caller);
    }

    fn caller(&mut self, caller: u64) -> &mut Caller {
        self.tick += 1;
        if !self.callers.contains_key(&caller)
            && self.callers.len() >= MOST_CALLERS
            && let Some(oldest) = self.callers.iter().min_by_key(|(_, c)| c.heard).map(|(k, _)| *k)
        {
            self.callers.remove(&oldest);
        }
        let one = self.callers.entry(caller).or_default();
        one.heard = self.tick;
        if one.said.len() > MOST_SPANS {
            // what is due to be said again anyway need not be remembered
            let calls = one.calls;
            one.said.retain(|_, at| calls < *at + RESAY);
        }
        one
    }
}

fn say_pieces(pieces: &[Piece<'_>], memory: &mut Caller, say: Say, writer: &mut Writer, said: &mut Said) {
    for piece in pieces {
        match piece {
            Piece::Text(text) => writer.write(text),
            Piece::Span { kind: Kind::Alike, full, .. } => {
                if say == Say::All {
                    say_pieces(full, memory, say, writer, said);
                    continue;
                }
                let mut lines = Writer::new();
                say_pieces(full, memory, say, &mut lines, said);
                // An id is written one way first (as a caller reads the whole answer): "Rectangle ue5 (id 229)" and
                // "Rectangle ue6 (id 230)" differ in two places, "Rectangle 229" and "Rectangle 230" in one.
                let whole = one_id(&lines.done());
                let (folded, gone) = fold_runs(&whole);
                said.folded += gone;
                said.saved += whole.len().saturating_sub(folded.len());
                writer.write(&folded);
            }
            Piece::Span { known_by, kind, full, brief } => {
                let quiet = *kind == Kind::Quiet;
                let known = hash(known_by);
                let in_full = say == Say::All
                    || (!quiet
                        && match memory.said.get(&known) {
                            Some(at) => memory.calls >= *at + RESAY,
                            None => true,
                        });
                if in_full {
                    if say == Say::Once {
                        memory.said.insert(known, memory.calls);
                    }
                    said.full += 1;
                    say_pieces(full, memory, say, writer, said);
                } else {
                    if quiet {
                        said.quiet += 1;
                    } else {
                        said.brief += 1;
                    }
                    let before = writer.text.len();
                    writer.touched = true;
                    say_pieces(brief, memory, say, writer, said);
                    writer.touched = true;
                    let brief_len = writer.text.len().saturating_sub(before);
                    said.saved += length_in_full(full).saturating_sub(brief_len);
                }
            }
        }
    }
}

/// How long the pieces are with every span in full.
fn length_in_full(pieces: &[Piece<'_>]) -> usize {
    pieces.iter().map(|p| match p { Piece::Text(t) => t.len(), Piece::Span { full, .. } => length_in_full(full) }).sum()
}

/// The text with every span in full and no mark left: for what is not an answer to a caller - a file, a window, a script.
pub fn plain(text: &str, marks: &Marks<'_>) -> String {
    Memory::new().trim(0, text, marks, Say::All).text
}

/// A line as what stands around its whole numbers, and the numbers: "ADDED Rectangle 269 << page 2" is three texts and
/// "269", "2". A whole number stands between blanks (or at the line's ends; a comma may follow it) and is written
/// without a leading nought. None for a line that is not to be folded: one with a quotation mark, a tab or a bar in it -
/// a text of the document's, a row of a table - or with no whole number.
fn shape(line: &str) -> Option<(Vec<&str>, Vec<&str>)> {
    if line.contains(['"', '\t', '|']) {
        return None;
    }
    let bytes = line.as_bytes();
    let (mut texts, mut numbers) = (Vec::new(), Vec::new());
    let mut from = 0; // where the text before the next number begins
    let mut at = 0;
    while at < bytes.len() {
        if !bytes[at].is_ascii_digit() {
            at += 1;
            continue;
        }
        let end = at + bytes[at..].iter().take_while(|b| b.is_ascii_digit()).count();
        let alone = (at == 0 || bytes[at - 1] == b' ') && matches!(bytes.get(end), None | Some(b' ') | Some(b','));
        if alone && end - at <= 9 && (bytes[at] != b'0' || end - at == 1) {
            texts.push(&line[from..at]);
            numbers.push(&line[at..end]);
            from = end;
        }
        at = end;
    }
    if numbers.is_empty() {
        return None;
    }
    texts.push(&line[from..]);
    Some((texts, numbers))
}

/// Whole numbers as a list: three or more that count up by one as "269-272", the others each by itself.
fn listed(numbers: &[u32]) -> String {
    let mut out = String::new();
    let mut at = 0;
    while at < numbers.len() {
        let mut end = at + 1;
        while end < numbers.len() && numbers[end - 1].checked_add(1) == Some(numbers[end]) {
            end += 1;
        }
        if end - at < 3 {
            end = at + 1;
        }
        if !out.is_empty() {
            out.push_str(", ");
        }
        out.push_str(&numbers[at].to_string());
        if end - at >= 3 {
            out.push('-');
            out.push_str(&numbers[end - 1].to_string());
        }
        at = end;
    }
    out
}

/// Lines one after another that are alike but for one whole number, as one line: the first of them, with the numbers of
/// all of them where its own stood - "ADDED Rectangle 269-272 << page 2" for four lines. Nothing is lost: each line can
/// be read back out of it. The text, and how many lines went into another.
pub fn fold_runs(text: &str) -> (String, usize) {
    let lines: Vec<&str> = text.split('\n').collect();
    let mut out = String::with_capacity(text.len());
    let mut gone = 0;
    let mut at = 0;
    while at < lines.len() {
        if at > 0 {
            out.push('\n');
        }
        let mut run = 1;
        if let Some((texts, numbers)) = shape(lines[at]) {
            // which number differs in the next line decides what the run is a run of
            let differs = |other: &[&str]| -> Option<usize> {
                let mut found = None;
                for (i, (a, b)) in numbers.iter().zip(other).enumerate() {
                    if a != b {
                        if found.is_some() {
                            return None;
                        }
                        found = Some(i);
                    }
                }
                found
            };
            let mut which: Option<usize> = None;
            let mut values: Vec<u32> = Vec::new();
            while let Some(next) = lines.get(at + run)
                && let Some((next_texts, next_numbers)) = shape(next)
                && next_texts == texts
                && let Some(k) = differs(&next_numbers)
                && which.is_none_or(|w| w == k)
                && let Ok(value) = next_numbers[k].parse::<u32>()
            {
                which = Some(k);
                values.push(value);
                run += 1;
            }
            if let Some(k) = which
                && let Ok(first) = numbers[k].parse::<u32>()
            {
                values.insert(0, first);
                for (i, number) in numbers.iter().enumerate() {
                    out.push_str(texts[i]);
                    if i == k {
                        out.push_str(&listed(&values));
                    } else {
                        out.push_str(number);
                    }
                }
                out.push_str(texts[numbers.len()]);
                gone += run - 1;
                at += run;
                continue;
            }
            run = 1;
        }
        out.push_str(lines[at]);
        at += run;
    }
    (out, gone)
}

/// A table's rows that begin with an object's Self and its class - "u15a", a tab, "0x6201" - begin with the id a script
/// reads instead.
fn rows_by_id(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for (n, line) in text.split('\n').enumerate() {
        if n > 0 {
            out.push('\n');
        }
        if let Some(rest) = line.strip_prefix('u')
            && let Some(tab) = rest.find('\t')
            && (1..=8).contains(&tab)
            && rest[tab + 1..].starts_with("0x")
            && rest[..tab].bytes().all(|b| matches!(b, b'0'..=b'9' | b'a'..=b'f'))
            && let Ok(id) = u32::from_str_radix(&rest[..tab], 16)
        {
            out.push_str(&id.to_string());
            out.push_str(&rest[tab..]);
        } else {
            out.push_str(line);
        }
    }
    out
}

/// An object's id written one way. The plug-in's reports name an object twice over - "u103 (id 259)": its Self in the
/// snippet (u and the id in hexadecimal) and the id a script reads - and a story by the Self of the frame it is in, "in
/// u112". A caller needs the id a script reads: "259", "in frame 274". Only a pair that is one number both ways is taken
/// for one, and a frame's Self only right after such a pair, so a text that merely looks like it stays as it is. A table's
/// rows that begin with a Self and a class id ("u15a", a tab, "0x6201") begin with the id a script reads.
pub fn one_id(text: &str) -> String {
    let said = self_and_id(text);
    if said.contains("able u") { table_ids(&said) } else { said }
}

/// A table named by its Self - "Table u8ebi901": its story's Self, "i", and the table's own id in hexadecimal - by that id as a
/// script reads it, "Table 2305", the way run_python names it (2026-12-20, a tester's: task_diff and run_python spelled one
/// table two ways). Only after "Table " or "table ", and only a Self of exactly that shape (a cell's, longer, stays).
fn table_ids(text: &str) -> String {
    let bytes = text.as_bytes();
    let hex_digit = |b: u8| matches!(b, b'0'..=b'9' | b'a'..=b'f');
    let in_a_word = |b: u8| b.is_ascii_alphanumeric() || b == b'_';
    let mut out = String::with_capacity(text.len());
    let mut copied = 0; // text[..copied] is said already
    let mut at = 0;
    while at < text.len() {
        let Some(head) = ["Table u", "table u"].iter().filter_map(|h| text[at..].find(h).map(|f| at + f)).min() else { break };
        let from = head + "Table u".len();
        at = from;
        if head > 0 && in_a_word(bytes[head - 1]) {
            continue;
        }
        let story = bytes[from..].iter().take_while(|b| hex_digit(**b)).count();
        if story == 0 || story > 8 || bytes.get(from + story) != Some(&b'i') {
            continue;
        }
        let own = from + story + 1;
        let digits = bytes[own..].iter().take_while(|b| hex_digit(**b)).count();
        if digits == 0 || digits > 8 || bytes.get(own + digits).is_some_and(|b| in_a_word(*b)) {
            continue;
        }
        let Ok(id) = u32::from_str_radix(&text[own..own + digits], 16) else { continue };
        out.push_str(&text[copied..head + "Table ".len()]);
        out.push_str(&id.to_string());
        copied = own + digits;
        at = copied;
    }
    out.push_str(&text[copied..]);
    out
}

/// "u103 (id 259)" as "259" (one_id's first half).
fn self_and_id(text: &str) -> String {
    let rows;
    let text = if text.contains("\t0x") {
        rows = rows_by_id(text);
        rows.as_str()
    } else {
        text
    };
    const MID: &str = " (id ";
    const IN: &str = " in u";
    let hex_digit = |b: &u8| matches!(b, b'0'..=b'9' | b'a'..=b'f');
    let in_a_word = |b: &u8| b.is_ascii_alphanumeric() || *b == b'_';
    let bytes = text.as_bytes();
    let mut out = String::with_capacity(text.len());
    let mut copied = 0; // text[..copied] is said already
    let mut at = 0;
    while let Some(found) = text[at..].find(MID) {
        let mid = at + found;
        at = mid + MID.len();
        // after it the id, and ")"
        let digits = bytes[at..].iter().take_while(|b| b.is_ascii_digit()).count();
        if digits == 0 || bytes.get(at + digits) != Some(&b')') {
            continue;
        }
        let Ok(id) = text[at..at + digits].parse::<u32>() else { continue };
        // before it the Self: a word of its own, "u" and the same number in hexadecimal
        let hex = bytes[copied..mid].iter().rev().take_while(|b| hex_digit(b)).count();
        let start = mid - hex;
        if hex == 0 || hex > 8 || start <= copied || bytes[start - 1] != b'u' {
            continue;
        }
        let u = start - 1;
        if (u > 0 && in_a_word(&bytes[u - 1])) || u32::from_str_radix(&text[start..mid], 16) != Ok(id) {
            continue;
        }
        out.push_str(&text[copied..u]);
        out.push_str(&text[at..at + digits]);
        copied = at + digits + 1;
        at = copied;
        // and right after it the frame a story is in, by its Self
        if text[copied..].starts_with(IN) {
            let from = copied + IN.len();
            let end = from + bytes[from..].iter().take_while(|b| hex_digit(b)).count();
            if (1..=8).contains(&(end - from))
                && bytes.get(end).is_none_or(|b| !in_a_word(b))
                && !text[end..].starts_with(MID)
                && let Ok(frame) = u32::from_str_radix(&text[from..end], 16)
            {
                out.push_str(" in frame ");
                out.push_str(&frame.to_string());
                copied = end;
                at = end;
            }
        }
    }
    out.push_str(&text[copied..]);
    out
}

/// Changes of one thing, each a name and what changed ("stroke weight", "1 pt -> 3 pt"), as the lines to say: names that
/// changed alike on one line - "corner top left none -> rounded (the same: corner top right, ...)" - where that is the
/// shorter way to say it, a line where its first name stood. A change with nothing after the name is the name alone.
pub fn same_changes(changes: &[(&str, &str)]) -> Vec<String> {
    let one = |name: &str, change: &str| if change.is_empty() { name.to_string() } else { format!("{name} {change}") };
    let mut lines: Vec<String> = Vec::new();
    let mut done = vec![false; changes.len()];
    for at in 0..changes.len() {
        if done[at] {
            continue;
        }
        let (name, change) = changes[at];
        let alike: Vec<usize> = (at + 1..changes.len()).filter(|&i| !done[i] && changes[i].1 == change).collect();
        if !change.is_empty() && !alike.is_empty() {
            let others: Vec<&str> = alike.iter().map(|&i| changes[i].0).collect();
            let together = format!("{} (the same: {})", one(name, change), others.join(", "));
            let apart: usize = one(name, change).len() + alike.iter().map(|&i| 2 + one(changes[i].0, change).len()).sum::<usize>();
            if together.len() < apart {
                for i in alike {
                    done[i] = true;
                }
                lines.push(together);
                continue;
            }
        }
        lines.push(one(name, change));
    }
    lines
}

#[cfg(test)]
mod tests {
    #[test]
    fn one_id_names_a_table_by_its_id() {
        assert_eq!(one_id("  touched  Table u8ebi901 | on p.1"), "  touched  Table 2305 | on p.1");
        assert_eq!(one_id("table u8ebi901, and Cell u8ebi901i3 stays"), "table 2305, and Cell u8ebi901i3 stays");
        assert_eq!(one_id("MyTable u8ebi901"), "MyTable u8ebi901");
        assert_eq!(one_id("Table u8ebi901i3"), "Table u8ebi901i3");
        assert_eq!(one_id("Table u8eb (id 2283)"), "Table 2283");
    }

    use super::*;

    const M: Marks<'static> = Marks { open: "<<", key: "::", alt: "||", close: ">>" };

    fn once(memory: &mut Memory, text: &str) -> String {
        memory.trim(1, text, &M, Say::Once).text
    }

    #[test]
    fn a_span_is_said_once_and_a_fact_every_time() {
        let mut memory = Memory::new();
        let text = "[i] not yet compared: \"A\"<< - task_diff when the request is done.>>\nnext";
        assert_eq!(once(&mut memory, text), "[i] not yet compared: \"A\" - task_diff when the request is done.\nnext");
        assert_eq!(once(&mut memory, text), "[i] not yet compared: \"A\"\nnext");
        assert_eq!(once(&mut memory, text), "[i] not yet compared: \"A\"\nnext");
    }

    #[test]
    fn the_brief_form_stands_in_after_the_first_time() {
        let mut memory = Memory::new();
        let text = "values differ<< - each one: C:\\Temp\\values.txt||, each in values.txt>>.";
        assert_eq!(once(&mut memory, text), "values differ - each one: C:\\Temp\\values.txt.");
        assert_eq!(once(&mut memory, text), "values differ, each in values.txt.");
    }

    #[test]
    fn each_caller_hears_it_once() {
        let mut memory = Memory::new();
        let text = "a<< b>>";
        assert_eq!(memory.trim(1, text, &M, Say::Once).text, "a b");
        assert_eq!(memory.trim(2, text, &M, Say::Once).text, "a b");
        assert_eq!(memory.trim(1, text, &M, Say::Once).text, "a");
        assert_eq!(memory.trim(2, text, &M, Say::Once).text, "a");
    }

    #[test]
    fn it_is_said_again_after_resay_calls_and_after_forget() {
        let mut memory = Memory::new();
        let text = "a<< b>>";
        assert_eq!(once(&mut memory, text), "a b");
        for _ in 1..RESAY {
            assert_eq!(once(&mut memory, text), "a");
        }
        assert_eq!(once(&mut memory, text), "a b");
        assert_eq!(once(&mut memory, text), "a");
        memory.forget(1);
        assert_eq!(once(&mut memory, text), "a b");
    }

    #[test]
    fn calls_without_a_span_count_towards_resay() {
        let mut memory = Memory::new();
        assert_eq!(once(&mut memory, "a<< b>>"), "a b");
        for _ in 1..RESAY {
            assert_eq!(once(&mut memory, "plain"), "plain");
        }
        assert_eq!(once(&mut memory, "a<< b>>"), "a b");
    }

    #[test]
    fn say_all_says_everything_and_remembers_nothing() {
        let mut memory = Memory::new();
        let text = "a<< b|| c>>";
        assert_eq!(memory.trim(1, text, &M, Say::All).text, "a b");
        assert_eq!(memory.trim(1, text, &M, Say::All).text, "a b");
        assert_eq!(once(&mut memory, text), "a b");
        assert_eq!(memory.trim(1, text, &M, Say::All).text, "a b");
        assert_eq!(once(&mut memory, text), "a c");
    }

    #[test]
    fn a_name_makes_one_explanation_of_texts_that_vary() {
        let mut memory = Memory::new();
        assert_eq!(once(&mut memory, "x<<helpers:: 2 kept: how to use them>>"), "x 2 kept: how to use them");
        assert_eq!(once(&mut memory, "x<<helpers:: 3 kept: how to use them|| (3 kept)>>"), "x (3 kept)");
    }

    #[test]
    fn twice_in_one_answer_is_said_once() {
        let mut memory = Memory::new();
        assert_eq!(once(&mut memory, "p<< why>>\nq<< why>>\n"), "p why\nq\n");
    }

    #[test]
    fn a_line_left_empty_goes_and_blanks_at_a_line_end_go() {
        let mut memory = Memory::new();
        let text = "head\n<<a whole line of explanation>>\nfact   <<(explained)>>\ntail\n";
        assert_eq!(once(&mut memory, text), "head\na whole line of explanation\nfact   (explained)\ntail\n");
        assert_eq!(once(&mut memory, text), "head\nfact\ntail\n");
    }

    #[test]
    fn a_blank_line_is_not_doubled_where_a_line_went() {
        let mut memory = Memory::new();
        let text = "A\n\n<<hint>>\n\nB";
        assert_eq!(once(&mut memory, text), "A\n\nhint\n\nB");
        assert_eq!(once(&mut memory, text), "A\n\nB");
        let last = "A\n<<hint>>";
        assert_eq!(once(&mut memory, last), "A\n");
        let first = "<<hint>>\n\nB";
        assert_eq!(once(&mut memory, first), "B");
    }

    #[test]
    fn lines_no_span_stood_on_are_never_touched() {
        let mut memory = Memory::new();
        let text = "a  \n\n\n\n  b\t\n<<x>>\n";
        once(&mut memory, text);
        assert_eq!(once(&mut memory, text), "a  \n\n\n\n  b\t\n");
    }

    #[test]
    fn a_span_in_a_span() {
        let mut memory = Memory::new();
        let text = "f<< outer<< inner>> more|| o>>";
        assert_eq!(once(&mut memory, text), "f outer inner more");
        assert_eq!(once(&mut memory, text), "f o");
        // the inner one was said with the outer: brief now
        assert_eq!(once(&mut memory, "g<< inner>>"), "g");
    }

    #[test]
    fn a_span_several_lines_long() {
        let mut memory = Memory::new();
        let text = "list:<<\n  how to read it\n  and more>>\n  row 1\n";
        assert_eq!(once(&mut memory, text), "list:\n  how to read it\n  and more\n  row 1\n");
        assert_eq!(once(&mut memory, text), "list:\n  row 1\n");
    }

    #[test]
    fn marks_out_of_place_are_dropped_and_a_cut_span_is_closed() {
        let mut memory = Memory::new();
        assert_eq!(once(&mut memory, "a>> b|| c:: d"), "a b c d");
        assert_eq!(once(&mut memory, "a<< cut short"), "a cut short");
        assert_eq!(once(&mut memory, "a<< cut short"), "a");
        assert_eq!(once(&mut memory, "k<<n::full|| brief cut"), "kfull");
        assert_eq!(plain("a<< b|| c>> d<<n:: e>>", &M), "a b d e");
    }

    #[test]
    fn unusable_marks_leave_the_text_as_it_is() {
        let mut memory = Memory::new();
        let bad = Marks { open: "<", key: "<<", alt: "|", close: ">" };
        assert_eq!(memory.trim(1, "a<b>", &bad, Say::Once).text, "a<b>");
    }

    #[test]
    fn what_was_saved_is_counted() {
        let mut memory = Memory::new();
        let text = "a<< twelve chars|| two>>";
        let first = memory.trim(1, text, &M, Say::Once);
        assert_eq!((first.full, first.brief, first.saved), (1, 0, 0));
        let second = memory.trim(1, text, &M, Say::Once);
        assert_eq!((second.full, second.brief, second.saved), (0, 1, " twelve chars".len() - " two".len()));
    }

    #[test]
    fn the_callers_remembered_are_bounded() {
        let mut memory = Memory::new();
        for caller in 0..(MOST_CALLERS as u64 + 5) {
            memory.trim(caller, "a<< b>>", &M, Say::Once);
        }
        assert!(memory.callers.len() <= MOST_CALLERS);
        // the newest is still known
        assert_eq!(memory.trim(MOST_CALLERS as u64 + 4, "a<< b>>", &M, Say::Once).text, "a");
        // the oldest was forgotten, and hears it again
        assert_eq!(memory.trim(0, "a<< b>>", &M, Say::Once).text, "a b");
    }

    #[test]
    fn spans_that_vary_do_not_pile_up() {
        let mut memory = Memory::new();
        for i in 0..(MOST_SPANS as u64 + RESAY + 50) {
            let text = format!("a<< explanation {i}>>");
            assert_eq!(once(&mut memory, &text), format!("a explanation {i}"));
        }
        assert!(memory.callers[&1].said.len() <= MOST_SPANS + 1);
    }

    #[test]
    fn changes_that_say_the_same_are_one_line_when_shorter() {
        let corners = [
            ("corner top left", "none -> rounded 5 pt"),
            ("corner top right", "none -> rounded 5 pt"),
            ("stroke weight", "1 pt -> 3 pt"),
            ("corner bottom left", "none -> rounded 5 pt"),
            ("corner bottom right", "none -> rounded 5 pt"),
        ];
        assert_eq!(
            same_changes(&corners),
            vec![
                "corner top left none -> rounded 5 pt (the same: corner top right, corner bottom left, corner bottom right)".to_string(),
                "stroke weight 1 pt -> 3 pt".to_string(),
            ]
        );
        // two short ones are no shorter together: each stays where it stood
        let short = [("locked", "yes -> no"), ("fill", "\"A\" -> \"B\""), ("visible", "yes -> no")];
        assert_eq!(same_changes(&short), vec!["locked yes -> no", "fill \"A\" -> \"B\"", "visible yes -> no"]);
        assert_eq!(same_changes(&[]), Vec::<String>::new());
        assert_eq!(same_changes(&[("a", ""), ("b", "")]), vec!["a", "b"]);
    }

    #[test]
    fn an_id_is_written_one_way() {
        assert_eq!(one_id("  touched  Story ue9 (id 233) in ufb, \"First\" | on p.1"), "  touched  Story 233 in frame 251, \"First\" | on p.1");
        assert_eq!(one_id("Rectangle u103 (id 259) label \"A\"\n  created  TextFrame u112 (id 274) | on p.1"), "Rectangle 259 label \"A\"\n  created  TextFrame 274 | on p.1");
        assert_eq!(one_id("\nu104 (id 260)\t57"), "\n260\t57");
        assert_eq!(one_id("u1 (id 1), u2 (id 2)"), "1, 2");
        assert_eq!(one_id("story uffffffff (id 4294967295): 3 record(s)"), "story 4294967295: 3 record(s)");
    }

    #[test]
    fn what_only_looks_like_an_id_pair_stays() {
        for text in [
            "u10 (id 10)",                  // not one number: 0x10 is 16
            "menu10 (id 16)",               // the u is inside a word
            "u (id 5)",
            "(id 5)",
            "U1F (id 31)",
            "u1f (id 31",
            "u1f (id x)",
            "u1f  (id 31)",
            "u123456789 (id 1)",
            "nothing here",
            "",
        ] {
            assert_eq!(one_id(text), text, "{text}");
        }
    }

    #[test]
    fn a_frame_is_named_only_right_after_an_id_pair() {
        assert_eq!(one_id("Story u1 (id 1) in use"), "Story 1 in use");
        assert_eq!(one_id("Story u1 (id 1) in u2x"), "Story 1 in u2x");
        assert_eq!(one_id("Story u1 (id 1) in u2"), "Story 1 in frame 2");
        assert_eq!(one_id("Story u1 (id 1) in u2 (id 2)"), "Story 1 in 2");
        assert_eq!(one_id("left in u2, Story u1 (id 1)"), "left in u2, Story 1");
        assert_eq!(one_id("日本語u1f (id 31)と"), "日本語31と");
    }

    #[test]
    fn a_caller_is_never_told_a_quiet_span_in_full() {
        let mut memory = Memory::new();
        let text = "by Apply Attributes<<!:: (0x6e4d)>>, 3 pt<<!::; dialogs 0||; ->>";
        let first = memory.trim(1, text, &M, Say::Once);
        assert_eq!(first.text, "by Apply Attributes, 3 pt; -");
        assert_eq!((first.full, first.brief, first.quiet), (0, 0, 2));
        assert_eq!(first.saved, " (0x6e4d)".len() + "; dialogs 0".len() - "; -".len());
        assert_eq!(memory.trim(1, text, &M, Say::Once).text, "by Apply Attributes, 3 pt; -");
        assert_eq!(memory.trim(1, text, &M, Say::All).text, "by Apply Attributes (0x6e4d), 3 pt; dialogs 0");
        assert_eq!(plain(text, &M), "by Apply Attributes (0x6e4d), 3 pt; dialogs 0");
        // a span that is nothing but the name is an explanation like any other
        assert_eq!(memory.trim(2, "a<<!>>b", &M, Say::Once).text, "a!b");
    }

    #[test]
    fn lines_alike_but_for_one_number_are_one_line_to_a_caller() {
        let mut memory = Memory::new();
        let list = "  ADDED    TextFrame 265  on page 1\n  ADDED    Rectangle 269  on page 2\n  ADDED    Rectangle 270  on page 2\n  ADDED    Rectangle 271  on page 2\n  ADDED    Rectangle 272  on page 2\n  ADDED    TextFrame 292  on page 2\n";
        let text = format!("head\n<<~::{list}>>tail");
        let said = memory.trim(1, &text, &M, Say::Once);
        assert_eq!(said.text, "head\n  ADDED    TextFrame 265  on page 1\n  ADDED    Rectangle 269-272  on page 2\n  ADDED    TextFrame 292  on page 2\ntail");
        assert_eq!(said.folded, 3);
        assert_eq!(said.saved, 3 * "  ADDED    Rectangle 269  on page 2\n".len() - "-272".len());
        assert_eq!(memory.trim(1, &text, &M, Say::All).text, format!("head\n{list}tail"));
        assert_eq!(plain(&text, &M), format!("head\n{list}tail"));
        // outside such a span no line is folded
        assert_eq!(memory.trim(1, list, &M, Say::Once).text, list);
    }

    #[test]
    fn what_is_folded_and_what_is_not() {
        // numbers that do not count up by one stand each by itself; two that do, too
        assert_eq!(fold_runs("Story 247\nStory 274\nStory 301"), ("Story 247, 274, 301".to_string(), 2));
        assert_eq!(fold_runs("item 5\nitem 6"), ("item 5, 6".to_string(), 1));
        assert_eq!(fold_runs("item 5\nitem 6\nitem 7\nitem 9"), ("item 5-7, 9".to_string(), 3));
        // a comma after the number stays after the list
        assert_eq!(fold_runs("frame 12, page 3\nframe 13, page 3\nframe 14, page 3"), ("frame 12-14, page 3".to_string(), 2));
        // which number differs is decided by the first two lines: a line that differs elsewhere begins anew
        assert_eq!(fold_runs("a 1 b 5\na 2 b 5\na 2 b 6"), ("a 1, 2 b 5\na 2 b 6".to_string(), 1));
        // two numbers differ: not alike
        assert_eq!(fold_runs("a 1 b 5\na 2 b 6").1, 0);
        // a text of the document's, a table's row, a number that is part of a word, a leading nought, the same line twice
        for kept in ["label \"Item 1\"\nlabel \"Item 2\"", "1 | a\n2 | a", "1\ta\n2\ta", "p.1\np.2", "v 1.5\nv 1.6", "u1a\nu1b", "no 007\nno 008", "same 4\nsame 4", "x-1\nx-2", "(1)\n(2)", "n 1234567890\nn 1234567891"] {
            assert_eq!(fold_runs(kept), (kept.to_string(), 0), "{kept}");
        }
        // a blank line ends a run; the last line's feed stays
        assert_eq!(fold_runs("n 1\nn 2\n\nn 3\n"), ("n 1, 2\n\nn 3\n".to_string(), 1));
        assert_eq!(fold_runs(""), (String::new(), 0));
        // every line can be read back out of the folded one
        assert_eq!(fold_runs("+   ADDED    Story 7  on page 1\n+   ADDED    Story 9  on page 1"), ("+   ADDED    Story 7, 9  on page 1".to_string(), 1));
    }

    #[test]
    fn a_list_said_before_is_said_by_reference_and_folded_when_said() {
        let mut memory = Memory::new();
        let text = "<<<<~::n 1\nn 2\nn 3\n>>||(as listed before)\n>>end";
        assert_eq!(once(&mut memory, text), "n 1-3\nend");
        assert_eq!(once(&mut memory, text), "(as listed before)\nend");
        // a list that differs in one line is another list
        assert_eq!(once(&mut memory, "<<<<~::n 1\nn 2\nn 4\n>>||(as listed before)\n>>end"), "n 1, 2, 4\nend");
    }

    #[test]
    fn lines_alike_but_for_an_id_pair_are_folded_by_the_id_a_script_reads() {
        let mut memory = Memory::new();
        let list = "  ADDED    Rectangle ue5 (id 229)  on page 1\n  ADDED    Rectangle ue6 (id 230)  on page 1\n  ADDED    Rectangle ue7 (id 231)  on page 1\n";
        let text = format!("<<~::{list}>>end");
        assert_eq!(once(&mut memory, &text), "  ADDED    Rectangle 229-231  on page 1\nend");
        // to a caller told everything, both ways and every line
        assert_eq!(memory.trim(1, &text, &M, Say::All).text, format!("{list}end"));
    }

    #[test]
    fn a_table_row_begins_with_the_id_a_script_reads() {
        assert_eq!(one_id("uid\tclass\nud6\t0x50f\tpage 1\nu15a\t0x6201\tpage 1"), "uid\tclass\n214\t0x50f\tpage 1\n346\t0x6201\tpage 1");
        for kept in ["u15a\tpage", "u15g\t0x6201", "x u15a\t0x6201", "u\t0x1", "u123456789\t0x1"] {
            assert_eq!(one_id(kept), kept, "{kept}");
        }
    }
}
