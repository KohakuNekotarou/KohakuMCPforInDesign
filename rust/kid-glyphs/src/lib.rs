//! What a composed line draws for its characters (text.kesGlyphs, text.kesGlyphSubstitutions): which glyphs stand for which
//! characters, and what a glyph that is not its character's own is - a ligature, an alternate an OpenType feature gives, a
//! change of case, a glyph put in by its ID, a variation sequence, another character's glyph, or nothing the font explains.
//!
//! Nothing here talks to InDesign: the plug-in's KIDMCPGlyphRuns.cpp reads a run's glyphs from the wax, asks the font for
//! each character's own glyph and for what reaches a glyph, and this decides. Measured on InDesign 21.6 (2026-12-19):
//!   - The Roman and the Japanese composers keep one glyph for one character: a ligature's glyph stands at its first
//!     character and each character after it holds the font's space glyph, the ligature's width shared among them.
//!   - The World-Ready composer maps a glyph to its characters itself (one glyph, three characters).
//!   - One character can hold several glyphs (a sharp s in All Caps: two S).
//!   - The font answers what reaches a glyph: the characters and the features (IPMFont::GetAllOTGlyphAccess), and which
//!     character a glyph is the own glyph of (IGlyphUtils::GetUnicodeForGlyphID, checked back with GetGlyphID).
//!     A ligature a font has no feature for but a character of its own (Arial's U+FB03) is reached by neither feature.
//!
//! No unsafe code, no other crate.

#![forbid(unsafe_code)]

/// One glyph of a run as the wax maps it: its ID, and the run's characters it stands for.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RunGlyph {
    pub gid: i32,
    pub char_from: usize,
    pub char_count: usize,
}

/// Glyphs drawn for characters: glyph_count glyphs from glyph_from stand for char_count characters from char_from.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Cluster {
    pub char_from: usize,
    pub char_count: usize,
    pub glyph_from: usize,
    pub glyph_count: usize,
}

/// What a place of a line is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Kind {
    /// The characters' own glyphs, or nothing drawn that a reader would ask about (white space, a paragraph end).
    Own = 0,
    /// Several characters drawn as one glyph the font gives for them.
    Ligature = 1,
    /// One character drawn with another glyph the font gives for it.
    Alternate = 2,
    /// The glyph of the character's other case (All Caps, small caps a font has no glyphs for).
    Case = 3,
    /// A place holder that draws a glyph put in by its ID (the Glyphs panel).
    GlyphId = 4,
    /// A character and its variation selector.
    Variation = 5,
    /// The own glyph of a character that is not these, with no feature of the font leading there.
    OtherCharacter = 6,
    /// A glyph no character owns and no feature of the font gives for these characters.
    Unexplained = 7,
    /// Characters drawn as the one glyph of what they compose to: a letter and its combining accent.
    Composed = 8,
}

/// One way the font reaches a glyph: the characters, and whether only the 'aalt' feature leads there.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Access<'a> {
    pub chars: &'a [u32],
    pub aalt: bool,
}

/// One cluster with what the font says of it.
#[derive(Clone, Copy, Debug, Default)]
pub struct Place<'a> {
    /// The characters, and their compatibility decomposition (NFKD).
    pub chars: &'a [u32],
    pub chars_kd: &'a [u32],
    /// The glyphs drawn for them.
    pub glyphs: &'a [i32],
    /// Each character's own glyph in the font, set horizontally and vertically.
    pub own: &'a [i32],
    pub own_vertical: &'a [i32],
    /// For each glyph drawn, the character it is the own glyph of (0: none), and the NFKD of them all in order (empty
    /// when one has none).
    pub owners: &'a [u32],
    pub owners_kd: &'a [u32],
    /// How the font reaches the glyph, when one glyph is drawn.
    pub accesses: &'a [Access<'a>],
    /// The owners are the characters by canonical equivalence (their NFD is the same).
    pub canonical: bool,
}

const REPLACEMENT: u32 = 0xFFFD;
const SUBSTITUTE: u32 = 0x1A;
const OBJECT: u32 = 0xFFFC;

/// A character that draws nothing of its own and may stand inside what one glyph draws (Unicode's default ignorables).
pub fn is_unseen(c: u32) -> bool {
    matches!(c,
        0x00AD | 0x034F | 0x061C | 0x115F..=0x1160 | 0x17B4..=0x17B5 | 0x180B..=0x180F | 0x200B..=0x200F
        | 0x202A..=0x202E | 0x2060..=0x206F | 0x3164 | 0xFE00..=0xFE0F | 0xFEFF | 0xFFA0 | 0xFFF0..=0xFFF8
        | 0x1BCA0..=0x1BCA3 | 0x1D173..=0x1D17A | 0xE0000..=0xE0FFF)
}

/// A variation selector.
pub fn is_variation_selector(c: u32) -> bool {
    matches!(c, 0xFE00..=0xFE0F | 0xE0100..=0xE01EF | 0x180B..=0x180D | 0x180F)
}

/// An unseen character that is no variation selector - a discretionary hyphen, a zero width space, a joiner: it draws
/// nothing and changes no glyph. It may stand inside a ligature; after a glyph it is no part of what that glyph draws.
pub fn is_aside(c: u32) -> bool {
    is_unseen(c) && !is_variation_selector(c)
}

/// White space, a control character InDesign gives a meaning (a tab, a page number, an anchor), an inline object: what a
/// ligature never takes in.
pub fn is_white(c: u32) -> bool {
    c < 0x20 || (0x7F..=0x9F).contains(&c) || c == OBJECT || char::from_u32(c).is_some_and(char::is_whitespace)
}

fn is_blank(c: u32) -> bool {
    is_white(c) || is_unseen(c)
}

fn own_at(own: &[i32], at: usize) -> i32 {
    own.get(at).copied().unwrap_or(-1)
}

/// A run's glyphs gathered into what is drawn for which characters. glyphs is the run's, in order; chars, own and
/// own_vertical the run's characters and each one's own glyph in the run's font; space the font's space glyph.
/// A place holder - the space glyph standing for a character that is no white space, straight after a glyph that is not
/// its own character's - is taken into the cluster before it, and is not counted among the glyphs drawn.
/// An unseen character that is no selector (is_aside) is taken only inside a ligature - when a place holder of a
/// character that is seen follows it: after the last glyph of a word of small caps a discretionary hyphen is nothing of
/// that glyph (measured 2026-12-19: there it read the small cap's glyph, and after a plain letter the space glyph it is
/// drawn with).
pub fn clusters(glyphs: &[RunGlyph], chars: &[u32], own: &[i32], own_vertical: &[i32], space: i32) -> Vec<Cluster> {
    // The glyph at k is a place holder: the space glyph alone for one character that is no white space and whose own
    // glyph is another.
    let holder_at = |k: usize| -> bool {
        let g = glyphs[k];
        g.char_count == 1
            && glyphs.get(k + 1).is_none_or(|next| next.char_from != g.char_from || next.char_count != g.char_count)
            && space >= 0
            && g.gid == space
            && chars.get(g.char_from).is_some_and(|&c| !is_white(c))
            && own_at(own, g.char_from) != space
    };
    let aside_at = |at: usize| -> bool { chars.get(at).is_some_and(|&c| is_aside(c)) };
    let mut out: Vec<Cluster> = Vec::new();
    let mut i = 0;
    while i < glyphs.len() {
        let g = glyphs[i];
        let mut j = i + 1;
        while g.char_count > 0 && j < glyphs.len() && glyphs[j].char_from == g.char_from && glyphs[j].char_count == g.char_count {
            j += 1;
        }
        let cluster = Cluster { char_from: g.char_from, char_count: g.char_count, glyph_from: i, glyph_count: j - i };
        let holder = cluster.glyph_count == 1 && holder_at(i);
        let inside = holder && (!aside_at(g.char_from) || {
            let mut k = j;
            let mut at = g.char_from + 1;
            while k < glyphs.len() && holder_at(k) && glyphs[k].char_from == at && aside_at(at) {
                k += 1;
                at += 1;
            }
            k < glyphs.len() && holder_at(k) && glyphs[k].char_from == at
        });
        let taken = inside
            && out.last().is_some_and(|last| {
                let lead = glyphs[last.glyph_from].gid;
                last.glyph_count == 1
                    && last.char_count >= 1
                    && last.char_from + last.char_count == cluster.char_from
                    && lead >= 0
                    && lead != space
                    && lead != own_at(own, last.char_from)
                    && lead != own_at(own_vertical, last.char_from)
            });
        if taken {
            if let Some(last) = out.last_mut() {
                last.char_count += 1;
            }
        } else {
            out.push(cluster);
        }
        i = j;
    }
    out
}

/// True when a cluster has nothing to tell: nothing is drawn, only white space or unseen characters stand there, or every
/// character is drawn with its own glyph (as set horizontally or vertically). The font need not be asked about it.
pub fn is_plain(chars: &[u32], glyphs: &[i32], own: &[i32], own_vertical: &[i32]) -> bool {
    if chars.is_empty() || glyphs.is_empty() || glyphs.iter().any(|&g| g < 0) {
        return true;
    }
    if chars.len() == 1 && chars[0] == SUBSTITUTE {
        return false;
    }
    if chars.iter().all(|&c| is_blank(c)) {
        return true;
    }
    glyphs.len() == chars.len()
        && glyphs.iter().enumerate().all(|(i, &g)| g == own_at(own, i) || g == own_at(own_vertical, i))
}

fn seen(chars: &[u32]) -> Vec<u32> {
    chars.iter().copied().filter(|&c| !is_unseen(c)).collect()
}

/// For comparing what a glyph stands for with what is written: unseen characters dropped, and the characters InDesign
/// draws with another's glyph when the font lacks them taken as that one (a hyphen for the non-breaking hyphen).
fn folded(chars: &[u32]) -> Vec<u32> {
    chars
        .iter()
        .copied()
        .filter(|&c| !is_unseen(c))
        .map(|c| match c {
            0x2010 | 0x2011 => 0x2D,
            0x2044 => 0x2F,
            other => other,
        })
        .collect()
}

fn upper(chars: &[u32]) -> Vec<u32> {
    let mut out = Vec::with_capacity(chars.len());
    for &c in chars {
        match char::from_u32(c) {
            Some(ch) => out.extend(ch.to_uppercase().map(|u| if u == '\u{130}' { 'I' as u32 } else { u as u32 })),
            None => out.push(c),
        }
    }
    out
}

fn same_but_case(a: &[u32], b: &[u32]) -> bool {
    upper(&seen(a)) == upper(&seen(b))
}

/// What a cluster is, and which of its accesses says so (None where none does).
pub fn classify(p: &Place) -> (Kind, Option<usize>) {
    if is_plain(p.chars, p.glyphs, p.own, p.own_vertical) {
        return (Kind::Own, None);
    }
    if p.chars.len() == 1 && (p.chars[0] == SUBSTITUTE || p.chars[0] == REPLACEMENT) {
        return (Kind::GlyphId, None);
    }
    let visible = seen(p.chars);
    let several = visible.len() > 1 && p.glyphs.len() == 1;
    if p.glyphs.len() == 1 {
        if p.chars.len() >= 2 && !is_variation_selector(p.chars[0]) && p.chars[1..].iter().all(|&c| is_variation_selector(c)) {
            return (Kind::Variation, None);
        }
        let exact = |a: &Access| a.chars == p.chars;
        let loose = |a: &Access| seen(a.chars) == visible;
        let pick = p.accesses.iter().position(|a| !a.aalt && exact(a))
            .or_else(|| p.accesses.iter().position(|a| !a.aalt && loose(a)))
            .or_else(|| p.accesses.iter().position(|a| exact(a)))
            .or_else(|| p.accesses.iter().position(|a| loose(a)));
        if p.canonical && several {
            return (Kind::Composed, pick);
        }
        if pick.is_some() {
            return (if several { Kind::Ligature } else { Kind::Alternate }, pick);
        }
    }
    let owned = !p.owners.is_empty() && p.owners.len() == p.glyphs.len() && p.owners.iter().all(|&c| c != 0);
    if owned {
        if !p.owners_kd.is_empty() && !p.chars_kd.is_empty() && folded(p.owners_kd) == folded(p.chars_kd) {
            return (if several { Kind::Ligature } else { Kind::Alternate }, None);
        }
        if same_but_case(p.owners, p.chars) {
            return (Kind::Case, None);
        }
        return (Kind::OtherCharacter, None);
    }
    (Kind::Unexplained, None)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(s: &str) -> Vec<u32> {
        s.chars().map(|c| c as u32).collect()
    }

    fn one_for_one(gids: &[i32]) -> Vec<RunGlyph> {
        gids.iter().enumerate().map(|(i, &gid)| RunGlyph { gid, char_from: i, char_count: 1 }).collect()
    }

    fn cluster(char_from: usize, char_count: usize, glyph_from: usize, glyph_count: usize) -> Cluster {
        Cluster { char_from, char_count, glyph_from, glyph_count }
    }

    // Minion Pro as measured: o 80, f 71, i 74, c 68, e 70, the space 1, the ffi ligature 271.
    #[test]
    fn a_ligature_of_a_one_for_one_run_takes_its_place_holders() {
        let got = clusters(&one_for_one(&[80, 271, 1, 1, 68, 70]), &text("office"), &[80, 71, 71, 74, 68, 70], &[80, 71, 71, 74, 68, 70], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 3, 1, 1), cluster(4, 1, 4, 1), cluster(5, 1, 5, 1)]);
    }

    #[test]
    fn two_equal_glyphs_are_two_clusters() {
        let got = clusters(&one_for_one(&[80, 71, 71]), &text("off"), &[80, 71, 71], &[80, 71, 71], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn a_mapped_run_is_taken_as_the_wax_maps_it() {
        let glyphs = [RunGlyph { gid: 80, char_from: 0, char_count: 1 }, RunGlyph { gid: 271, char_from: 1, char_count: 3 }, RunGlyph { gid: 68, char_from: 4, char_count: 1 }];
        let got = clusters(&glyphs, &text("offic"), &[80, 71, 71, 74, 68], &[80, 71, 71, 74, 68], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 3, 1, 1), cluster(4, 1, 2, 1)]);
    }

    #[test]
    fn several_glyphs_of_one_character_are_one_cluster() {
        let glyphs = [RunGlyph { gid: 54, char_from: 0, char_count: 1 }, RunGlyph { gid: 54, char_from: 0, char_count: 1 }];
        assert_eq!(clusters(&glyphs, &[0xDF], &[137], &[137], 3), vec![cluster(0, 1, 0, 2)]);
    }

    #[test]
    fn white_space_after_a_substituted_glyph_is_not_taken() {
        // a small cap (302, the a's own 66), then an em space drawn with the space glyph (its own 3025), then a tab
        let got = clusters(&one_for_one(&[302, 1, 1]), &[0x61, 0x2003, 0x09], &[66, 3025, 0], &[66, 3025, 0], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn a_space_after_a_plain_letter_is_not_taken() {
        let got = clusters(&one_for_one(&[70, 1, 88]), &text("e w"), &[70, 1, 88], &[70, 1, 88], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn a_letter_drawn_blank_after_a_plain_letter_stands_alone() {
        let got = clusters(&one_for_one(&[70, 1]), &text("eh"), &[70, 73], &[70, 73], 1);
        assert_eq!(got.len(), 2);
    }

    #[test]
    fn a_selector_is_taken() {
        let got = clusters(&one_for_one(&[1481, 1]), &[0x845B, 0xE0100], &[7652, 0], &[7652, 0], 1);
        assert_eq!(got, vec![cluster(0, 2, 0, 1)]);
    }

    #[test]
    fn an_unseen_character_after_a_substituted_glyph_stands_alone() {
        // a small cap c (304, the c's own 68), a discretionary hyphen, a small cap d: the hyphen is nothing of the c's glyph
        let got = clusters(&one_for_one(&[304, 1, 305]), &[0x63, 0xAD, 0x64], &[68, 14, 69], &[68, 14, 69], 1);
        assert_eq!(got.len(), 3);
        // at the run's end, and two of them (a zero width space, a non-joiner)
        let got = clusters(&one_for_one(&[304, 1, 1]), &[0x63, 0x200B, 0x200C], &[68, 0, 0], &[68, 0, 0], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn an_unseen_character_inside_a_ligature_is_taken() {
        // o, f, a discretionary hyphen, f, i: the ffi ligature at the first f, place holders after it
        let got = clusters(&one_for_one(&[80, 271, 1, 1, 1]), &[0x6F, 0x66, 0xAD, 0x66, 0x69], &[80, 71, 14, 71, 74], &[80, 71, 14, 71, 74], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 4, 1, 1)]);
        // and one after the ligature's last letter is not
        let got = clusters(&one_for_one(&[277, 1, 1]), &[0x66, 0x69, 0xAD], &[71, 74, 14], &[71, 74, 14], 1);
        assert_eq!(got, vec![cluster(0, 2, 0, 1), cluster(2, 1, 2, 1)]);
    }

    fn place<'a>(chars: &'a [u32], glyphs: &'a [i32], own: &'a [i32]) -> Place<'a> {
        Place { chars, chars_kd: chars, glyphs, own, own_vertical: own, ..Place::default() }
    }

    #[test]
    fn own_glyphs_and_blanks_are_plain() {
        assert_eq!(classify(&place(&[0x68], &[73], &[73])).0, Kind::Own);
        assert_eq!(classify(&place(&[0x2003], &[3], &[3025])).0, Kind::Own);
        assert_eq!(classify(&place(&[0x0D], &[-1], &[0])).0, Kind::Own);
        assert_eq!(classify(&place(&[0x09], &[3], &[0])).0, Kind::Own);
        assert_eq!(classify(&place(&[0xFE00], &[1], &[0])).0, Kind::Own);
    }

    #[test]
    fn a_vertical_form_is_the_characters_own() {
        let p = Place { chars: &[0xFF08], chars_kd: &[0x28], glyphs: &[7900], own: &[700], own_vertical: &[7900], ..Place::default() };
        assert_eq!(classify(&p).0, Kind::Own);
    }

    #[test]
    fn a_ligature_a_feature_gives() {
        let chars = text("ffi");
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0], ..place(&chars, &[271], &[71, 71, 74]) };
        assert_eq!(classify(&p), (Kind::Ligature, Some(0)));
    }

    #[test]
    fn a_ligature_that_is_a_character_of_the_font() {
        // Arial: no feature, the glyph is U+FB03's own.
        let chars = text("ffi");
        let p = Place { owners: &[0xFB03], owners_kd: &chars, ..place(&chars, &[4232], &[73, 73, 76]) };
        assert_eq!(classify(&p), (Kind::Ligature, None));
    }

    #[test]
    fn an_alternate_prefers_the_feature_that_is_not_aalt() {
        let chars = text("s");
        let access = [Access { chars: &chars, aalt: true }, Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0], ..place(&chars, &[320], &[84]) };
        assert_eq!(classify(&p), (Kind::Alternate, Some(1)));
        let only = [Access { chars: &chars, aalt: true }];
        let p = Place { accesses: &only, owners: &[0], ..place(&chars, &[320], &[84]) };
        assert_eq!(classify(&p), (Kind::Alternate, Some(0)));
    }

    #[test]
    fn a_traditional_form_is_an_alternate_though_another_character_owns_the_glyph() {
        let chars = [0x56FD];
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0x570B], owners_kd: &[0x570B], ..place(&chars, &[4467], &[2051]) };
        assert_eq!(classify(&p), (Kind::Alternate, Some(0)));
    }

    #[test]
    fn the_other_case() {
        let p = Place { owners: &[0x43], owners_kd: &[0x43], ..place(&[0x63], &[36], &[68]) };
        assert_eq!(classify(&p).0, Kind::Case);
        let p = Place { owners: &[0x53, 0x53], owners_kd: &[0x53, 0x53], ..place(&[0xDF], &[54, 54], &[137]) };
        assert_eq!(classify(&p).0, Kind::Case);
        let p = Place { owners: &[0x130], owners_kd: &[0x49, 0x307], ..place(&[0x69], &[500], &[76]) };
        assert_eq!(classify(&p).0, Kind::Case);
        // with a soft hyphen taken into the cluster
        let p = Place { owners: &[0x43], owners_kd: &[0x43], ..place(&[0x63, 0xAD], &[36], &[68, 14]) };
        assert_eq!(classify(&p).0, Kind::Case);
    }

    #[test]
    fn another_characters_glyph() {
        // "hn" drawn with the Z caron's glyph, no feature leading there
        let chars = text("hn");
        let p = Place { owners: &[0x17D], owners_kd: &[0x5A, 0x30C], ..place(&chars, &[199], &[73, 79]) };
        assert_eq!(classify(&p), (Kind::OtherCharacter, None));
        // a letter drawn blank
        let p = Place { owners: &[0x20], owners_kd: &[0x20], ..place(&[0x68], &[1], &[73]) };
        assert_eq!(classify(&p).0, Kind::OtherCharacter);
    }

    #[test]
    fn a_ligature_the_font_gives_stays_one_whatever_owns_its_glyph() {
        let chars = text("hn");
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0x17D], owners_kd: &[0x5A, 0x30C], ..place(&chars, &[199], &[73, 79]) };
        assert_eq!(classify(&p), (Kind::Ligature, Some(0)));
    }

    #[test]
    fn a_glyph_put_in_by_its_id() {
        assert_eq!(classify(&place(&[0xFFFD], &[300], &[0])).0, Kind::GlyphId);
        assert_eq!(classify(&place(&[0x1A], &[9000], &[0])).0, Kind::GlyphId);
        // the replacement character drawn as the font has it is plain
        assert_eq!(classify(&place(&[0xFFFD], &[412], &[412])).0, Kind::Own);
    }

    #[test]
    fn a_variation_sequence() {
        let p = Place { owners: &[0], ..place(&[0x845B, 0xE0100], &[1481], &[7652, 0]) };
        assert_eq!(classify(&p).0, Kind::Variation);
    }

    #[test]
    fn a_composed_accent_and_a_fallback() {
        let chars = [0x65, 0x301];
        let p = Place { owners: &[0xE9], owners_kd: &chars, canonical: true, ..place(&chars, &[112], &[72, 1171]) };
        assert_eq!(classify(&p), (Kind::Composed, None));
        // a feature of the font that says so is named with it
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, ..p };
        assert_eq!(classify(&p), (Kind::Composed, Some(0)));
        // one character and its canonical twin (the Angstrom sign drawn with the A ring's glyph) is no composition
        let p = Place { chars_kd: &[0x41, 0x30A], owners: &[0xC5], owners_kd: &[0x41, 0x30A], canonical: true, ..place(&[0x212B], &[169], &[0]) };
        assert_eq!(classify(&p), (Kind::Alternate, None));
        // the non-breaking hyphen drawn with the hyphen's glyph (its NFKD is U+2010)
        let p = Place { chars_kd: &[0x2010], owners: &[0x2D], owners_kd: &[0x2D], ..place(&[0x2011], &[16], &[0]) };
        assert_eq!(classify(&p), (Kind::Alternate, None));
    }

    #[test]
    fn nothing_explains_it() {
        let p = Place { owners: &[0], ..place(&[0x68], &[900], &[73]) };
        assert_eq!(classify(&p), (Kind::Unexplained, None));
        // an access for other characters does not explain these
        let other = text("x");
        let access = [Access { chars: &other, aalt: false }];
        let p = Place { accesses: &access, owners: &[0], ..place(&[0x68], &[900], &[73]) };
        assert_eq!(classify(&p), (Kind::Unexplained, None));
    }

    #[test]
    fn short_lists_do_not_fault() {
        assert_eq!(classify(&Place::default()).0, Kind::Own);
        let p = Place { chars: &[0x68, 0x6E], chars_kd: &[], glyphs: &[199], own: &[], own_vertical: &[], owners: &[], owners_kd: &[], accesses: &[], canonical: false };
        assert_eq!(classify(&p).0, Kind::Unexplained);
        assert!(clusters(&[RunGlyph { gid: 1, char_from: 9, char_count: 1 }], &[], &[], &[], 1).len() == 1);
    }
}
