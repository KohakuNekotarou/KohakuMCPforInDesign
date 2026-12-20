//! The C entry points of what a composed line draws for its characters (`include/kid/kid_glyphs.h`, rust/kid-glyphs) -
//! text.kesGlyphs and text.kesGlyphSubstitutions, which the plug-in's KIDMCPGlyphRuns.cpp asks one run and one cluster at a
//! time.

use std::ffi::c_int;
use std::panic::{self, AssertUnwindSafe};

use kid_glyphs::{Access, Place, RunGlyph};

use crate::answer::{KidAnswer, answered, array_arg};
use crate::{put, quiet_panics};

/// One run's glyphs gathered into what is drawn for which characters. The answer: yes with four whole numbers a cluster,
/// in order - char_from, char_count, glyph_from, glyph_count.
///
/// # Safety
/// gids, glyph_char_from and glyph_char_count must each point to glyph_count readable numbers, and chars, own and
/// own_vertical each to char_count (any of them may be null when its count is 0).
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_glyphs_clusters(
    gids: *const i32,
    glyph_char_from: *const u32,
    glyph_char_count: *const u32,
    glyph_count: usize,
    chars: *const u32,
    own: *const i32,
    own_vertical: *const i32,
    char_count: usize,
    space: i32,
) -> *mut KidAnswer {
    if (glyph_count > 0 && (gids.is_null() || glyph_char_from.is_null() || glyph_char_count.is_null()))
        || (char_count > 0 && (chars.is_null() || own.is_null() || own_vertical.is_null()))
    {
        return answered(|| KidAnswer::no("a list of the run is missing"));
    }
    // SAFETY: by the contract above.
    let (gids, from, count, chars, own, own_vertical) = unsafe {
        (
            array_arg(gids, glyph_count),
            array_arg(glyph_char_from, glyph_count),
            array_arg(glyph_char_count, glyph_count),
            array_arg(chars, char_count),
            array_arg(own, char_count),
            array_arg(own_vertical, char_count),
        )
    };
    answered(|| {
        let glyphs: Vec<RunGlyph> = (0..gids.len())
            .map(|i| RunGlyph { gid: gids[i], char_from: from[i] as usize, char_count: count[i] as usize })
            .collect();
        let mut answer = KidAnswer::yes();
        for c in kid_glyphs::clusters(&glyphs, chars, own, own_vertical, space) {
            answer.count(c.char_from).count(c.char_count).count(c.glyph_from).count(c.glyph_count);
        }
        answer
    })
}

/// 1 when a cluster has nothing to tell - nothing drawn, white space, every character its own glyph - and the font need
/// not be asked about it. 0 otherwise, and on a missing list.
///
/// # Safety
/// chars, own and own_vertical must each point to char_count readable numbers, glyphs to glyph_count.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_glyphs_is_plain(
    chars: *const u32,
    own: *const i32,
    own_vertical: *const i32,
    char_count: usize,
    glyphs: *const i32,
    glyph_count: usize,
) -> c_int {
    if (char_count > 0 && (chars.is_null() || own.is_null() || own_vertical.is_null())) || (glyph_count > 0 && glyphs.is_null()) {
        return 0;
    }
    // SAFETY: by the contract above.
    let (chars, own, own_vertical, glyphs) =
        unsafe { (array_arg(chars, char_count), array_arg(own, char_count), array_arg(own_vertical, char_count), array_arg(glyphs, glyph_count)) };
    quiet_panics();
    panic::catch_unwind(AssertUnwindSafe(|| c_int::from(kid_glyphs::is_plain(chars, glyphs, own, own_vertical)))).unwrap_or(0)
}

/// 1 when every one of the characters is unseen and no variation selector (kid_glyphs::is_aside) - a discretionary
/// hyphen, a zero width space: they draw nothing and are no part of a glyph beside them. 0 otherwise, for no character,
/// and on a missing list.
///
/// # Safety
/// chars must point to char_count readable numbers.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_glyphs_all_aside(chars: *const u32, char_count: usize) -> c_int {
    if char_count == 0 || chars.is_null() {
        return 0;
    }
    // SAFETY: by the contract above.
    let chars = unsafe { array_arg(chars, char_count) };
    c_int::from(chars.iter().all(|&c| kid_glyphs::is_aside(c)))
}

/// `KidGlyphPlace` of kid_glyphs.h.
#[repr(C)]
pub struct KidGlyphPlace {
    chars: *const u32,
    char_count: usize,
    chars_kd: *const u32,
    chars_kd_count: usize,
    glyphs: *const i32,
    glyph_count: usize,
    own: *const i32,
    own_vertical: *const i32,
    owners: *const u32,
    owners_kd: *const u32,
    owners_kd_count: usize,
    access_chars: *const u32,
    access_lengths: *const u32,
    access_aalt: *const u8,
    access_count: usize,
    canonical: u8,
}

/// What a cluster is: the kind's number (kid_glyphs::Kind), with the index of the access that says so written to access
/// (-1: none). -1 - and -1 written - when the place or one of its lists is missing, or on an internal fault.
///
/// # Safety
/// place must be null or point to a readable KidGlyphPlace whose pointers each point to as many readable numbers as the
/// header states (null where that is 0); access must be null or writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_glyphs_classify(place: *const KidGlyphPlace, access: *mut i32) -> i32 {
    // SAFETY: access is null or writable by the contract above.
    unsafe { put(access, -1) };
    // SAFETY: place is null or readable by the contract above.
    let Some(p) = (unsafe { place.as_ref() }) else {
        return -1;
    };
    let missing = |pointer_is_null: bool, count: usize| count > 0 && pointer_is_null;
    if missing(p.chars.is_null(), p.char_count)
        || missing(p.own.is_null(), p.char_count)
        || missing(p.own_vertical.is_null(), p.char_count)
        || missing(p.chars_kd.is_null(), p.chars_kd_count)
        || missing(p.glyphs.is_null(), p.glyph_count)
        || missing(p.owners.is_null(), p.glyph_count)
        || missing(p.owners_kd.is_null(), p.owners_kd_count)
        || missing(p.access_lengths.is_null(), p.access_count)
        || missing(p.access_aalt.is_null(), p.access_count)
    {
        return -1;
    }
    // SAFETY: each list is as long as the header states, by the contract above.
    let (chars, chars_kd, glyphs, own, own_vertical, owners, owners_kd, lengths, aalt) = unsafe {
        (
            array_arg(p.chars, p.char_count),
            array_arg(p.chars_kd, p.chars_kd_count),
            array_arg(p.glyphs, p.glyph_count),
            array_arg(p.own, p.char_count),
            array_arg(p.own_vertical, p.char_count),
            array_arg(p.owners, p.glyph_count),
            array_arg(p.owners_kd, p.owners_kd_count),
            array_arg(p.access_lengths, p.access_count),
            array_arg(p.access_aalt, p.access_count),
        )
    };
    let Some(total) = lengths.iter().try_fold(0usize, |sum, &n| sum.checked_add(n as usize)) else {
        return -1;
    };
    if missing(p.access_chars.is_null(), total) {
        return -1;
    }
    // SAFETY: access_chars holds every access's characters one after another: total of them, by the contract above.
    let pool = unsafe { array_arg(p.access_chars, total) };
    quiet_panics();
    let outcome = panic::catch_unwind(AssertUnwindSafe(|| {
        let mut accesses = Vec::with_capacity(lengths.len());
        let mut at = 0usize;
        for (i, &n) in lengths.iter().enumerate() {
            accesses.push(Access { chars: &pool[at..at + n as usize], aalt: aalt[i] != 0 });
            at += n as usize;
        }
        kid_glyphs::classify(&Place { chars, chars_kd, glyphs, own, own_vertical, owners, owners_kd, accesses: &accesses, canonical: p.canonical != 0 })
    }));
    let Ok((kind, picked)) = outcome else {
        return -1;
    };
    // SAFETY: access is null or writable by the contract above.
    unsafe { put(access, picked.and_then(|i| i32::try_from(i).ok()).unwrap_or(-1)) };
    kind as i32
}

#[cfg(test)]
mod tests {
    use super::*;
    use kid_glyphs::Kind;

    #[test]
    fn a_ligature_through_the_c_entries() {
        let gids = [80, 271, 1, 1];
        let from = [0u32, 1, 2, 3];
        let count = [1u32, 1, 1, 1];
        let chars = [0x6Fu32, 0x66, 0x66, 0x69];
        let own = [80, 71, 71, 74];
        // SAFETY: every list is as long as its count.
        let answer = unsafe { kid_glyphs_clusters(gids.as_ptr(), from.as_ptr(), count.as_ptr(), 4, chars.as_ptr(), own.as_ptr(), own.as_ptr(), 4, 1) };
        let mut numbers: *const i64 = std::ptr::null();
        let mut n = 0usize;
        // SAFETY: the answer is this library's, read and then given back here.
        let got: Vec<i64> = unsafe {
            assert_eq!(crate::answer::kid_ok(answer), 1);
            crate::answer::kid_ints(answer, &mut numbers, &mut n);
            let got = std::slice::from_raw_parts(numbers, n).to_vec();
            crate::answer::kid_free(answer);
            got
        };
        assert_eq!(got, vec![0, 1, 0, 1, 1, 3, 1, 1]);

        let drawn = [271];
        let lengths = [3u32];
        let aalt = [0u8];
        let place = KidGlyphPlace {
            chars: chars[1..].as_ptr(),
            char_count: 3,
            chars_kd: chars[1..].as_ptr(),
            chars_kd_count: 3,
            glyphs: drawn.as_ptr(),
            glyph_count: 1,
            own: own[1..].as_ptr(),
            own_vertical: own[1..].as_ptr(),
            owners: [0u32].as_ptr(),
            owners_kd: std::ptr::null(),
            owners_kd_count: 0,
            access_chars: chars[1..].as_ptr(),
            access_lengths: lengths.as_ptr(),
            access_aalt: aalt.as_ptr(),
            access_count: 1,
            canonical: 0,
        };
        let mut access = 9;
        // SAFETY: the place's lists are as long as it states.
        let kind = unsafe { kid_glyphs_classify(&place, &mut access) };
        assert_eq!((kind, access), (Kind::Ligature as i32, 0));
        // SAFETY: the lists are as long as their counts.
        assert_eq!(unsafe { kid_glyphs_is_plain(chars.as_ptr(), own.as_ptr(), own.as_ptr(), 1, gids.as_ptr(), 1) }, 1);
        let unseen = [0xADu32, 0x200B];
        // SAFETY: the lists are as long as their counts; null is allowed.
        unsafe {
            assert_eq!(kid_glyphs_all_aside(unseen.as_ptr(), 2), 1);
            assert_eq!(kid_glyphs_all_aside(chars.as_ptr(), 1), 0);
            assert_eq!(kid_glyphs_all_aside([0xFE00u32].as_ptr(), 1), 0);
            assert_eq!(kid_glyphs_all_aside(std::ptr::null(), 0), 0);
        }
    }

    #[test]
    fn a_missing_list_is_no_answer() {
        let mut access = 9;
        // SAFETY: null is allowed.
        assert_eq!(unsafe { kid_glyphs_classify(std::ptr::null(), &mut access) }, -1);
        assert_eq!(access, -1);
    }
}
