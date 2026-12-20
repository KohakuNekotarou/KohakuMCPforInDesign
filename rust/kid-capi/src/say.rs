//! The C entry points of what an answer need not say again (include/kid/kid_say.h, rust/kid-answer).
//!
//! What each caller was told is kept here, in one memory behind a lock: an answer is said on InDesign's main thread or
//! on the door's listening thread (a ping answered without the main thread).

use std::sync::Mutex;

use kid_answer::{Marks, Memory, Say};

use crate::answer::{KidAnswer, KidSpan, answered, array_arg, of_pool};
use crate::bytes_arg;

static MEMORY: Mutex<Option<Memory>> = Mutex::new(None);

/// The memory, made at its first use. A lock a panic left poisoned is taken all the same: the memory is a record of
/// what was said, and the worst a half-written one does is say an explanation once more.
fn with_memory<T>(work: impl FnOnce(&mut Memory) -> T) -> T {
    let mut guard = MEMORY.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    work(guard.get_or_insert_with(Memory::new))
}

/// The caller's UTF-8 (invalid bytes read as U+FFFD).
fn utf8(bytes: &[u8]) -> String {
    String::from_utf8_lossy(bytes).into_owned()
}

/// The four marks out of the caller's pool: open, key, alt, close.
fn marks_of(pool: &[u8], spans: &[KidSpan]) -> Option<[String; 4]> {
    if spans.len() != 4 {
        return None;
    }
    Some([utf8(of_pool(pool, spans[0])), utf8(of_pool(pool, spans[1])), utf8(of_pool(pool, spans[2])), utf8(of_pool(pool, spans[3]))])
}

/// An answer as this caller is to read it. The answer: text 0, the text with no mark left; whole numbers - the spans
/// said in full, those said in brief, the bytes that saved, the spans a caller is never told in full, the lines folded
/// into another. A "no" when the marks are not four.
///
/// # Safety
/// text must be null or point to size readable bytes, pool to pool_size, marks to mark_count readable KidSpan.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_say_trim(caller: u64, text: *const u8, size: usize, pool: *const u8, pool_size: usize, marks: *const KidSpan, mark_count: usize, all: i32) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (text, pool, spans) = unsafe { (utf8(bytes_arg(text, size)), bytes_arg(pool, pool_size), array_arg(marks, mark_count)) };
    answered(|| {
        let Some(m) = marks_of(pool, spans) else {
            return KidAnswer::no(&b"the marks of a span are four: open, key, alt, close"[..]);
        };
        let marks = Marks { open: &m[0], key: &m[1], alt: &m[2], close: &m[3] };
        let said = with_memory(|memory| memory.trim(caller, &text, &marks, if all != 0 { Say::All } else { Say::Once }));
        let mut answer = KidAnswer::yes();
        answer.count(said.full).count(said.brief).count(said.saved).count(said.quiet).count(said.folded);
        answer.text(said.text.into_bytes());
        answer
    })
}

/// The text with every span in full and no mark left - for what is no answer to a caller. The answer: text 0.
///
/// # Safety
/// As kid_say_trim.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_say_plain(text: *const u8, size: usize, pool: *const u8, pool_size: usize, marks: *const KidSpan, mark_count: usize) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (text, pool, spans) = unsafe { (utf8(bytes_arg(text, size)), bytes_arg(pool, pool_size), array_arg(marks, mark_count)) };
    answered(|| {
        let Some(m) = marks_of(pool, spans) else {
            return KidAnswer::no(&b"the marks of a span are four: open, key, alt, close"[..]);
        };
        let marks = Marks { open: &m[0], key: &m[1], alt: &m[2], close: &m[3] };
        let mut answer = KidAnswer::yes();
        answer.text(kid_answer::plain(&text, &marks).into_bytes());
        answer
    })
}

/// After how many of a caller's calls an explanation is said in full again.
#[unsafe(no_mangle)]
pub extern "C" fn kid_say_resay() -> u64 {
    kid_answer::RESAY
}

/// An object's id written one way: "u103 (id 259)" as "259", and the frame named by its Self right after one, "in u112",
/// as "in frame 274". The answer: text 0.
///
/// # Safety
/// text must be null or point to size readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_say_ids(text: *const u8, size: usize) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let text = unsafe { utf8(bytes_arg(text, size)) };
    answered(|| {
        let mut answer = KidAnswer::yes();
        answer.text(kid_answer::one_id(&text).into_bytes());
        answer
    })
}

/// Everything said to this caller is forgotten: its next answers explain again.
#[unsafe(no_mangle)]
pub extern "C" fn kid_say_forget(caller: u64) {
    crate::quiet_panics();
    let _ = std::panic::catch_unwind(|| with_memory(|memory| memory.forget(caller)));
}

/// Changes of one thing as the lines to say, the ones that changed alike on one line where that is shorter. The spans
/// come in pairs - a name, then what changed. The answer: its texts, the lines in order.
///
/// # Safety
/// pool must be null or point to pool_size readable bytes, pairs to count readable KidSpan.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_say_same(pool: *const u8, pool_size: usize, pairs: *const KidSpan, count: usize) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (pool, spans) = unsafe { (bytes_arg(pool, pool_size), array_arg(pairs, count)) };
    answered(|| {
        let texts: Vec<String> = spans.iter().map(|span| utf8(of_pool(pool, *span))).collect();
        let changes: Vec<(&str, &str)> = texts.as_chunks::<2>().0.iter().map(|pair| (pair[0].as_str(), pair[1].as_str())).collect();
        let mut answer = KidAnswer::yes();
        for line in kid_answer::same_changes(&changes) {
            answer.text(line.into_bytes());
        }
        answer
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::answer::{kid_free, kid_ints, kid_ok, kid_text, kid_texts};

    /// The texts and whole numbers of an answer, which is given back.
    fn read(answer: *mut KidAnswer) -> (bool, Vec<String>, Vec<i64>) {
        // SAFETY: the answer is one of this library's, read before it is freed.
        unsafe {
            let ok = kid_ok(answer) == 1;
            let mut texts = Vec::new();
            for index in 0..kid_texts(answer) {
                let (mut text, mut len) = (std::ptr::null(), 0usize);
                kid_text(answer, index, &mut text, &mut len);
                texts.push(String::from_utf8_lossy(bytes_arg(text, len)).into_owned());
            }
            let (mut numbers, mut count) = (std::ptr::null(), 0usize);
            kid_ints(answer, &mut numbers, &mut count);
            let ints = array_arg(numbers, count).to_vec();
            kid_free(answer);
            (ok, texts, ints)
        }
    }

    fn laid_out(strings: &[&str]) -> (Vec<u8>, Vec<KidSpan>) {
        let (mut pool, mut spans) = (Vec::new(), Vec::new());
        for s in strings {
            spans.push(KidSpan { off: pool.len(), len: s.len() });
            pool.extend_from_slice(s.as_bytes());
        }
        (pool, spans)
    }

    #[test]
    fn said_once_through_the_c_entries() {
        let (pool, marks) = laid_out(&["\u{e}a1", "\u{1e}a1", "\u{1f}a1", "\u{f}a1"]);
        let text = "fact\u{e}a1 - how to go on\u{1f}a1 (said)\u{f}a1";
        let caller = 0xC0FFEE_u64; // this test's own: the memory is the library's one
        // SAFETY: each pointer with its own length.
        let trim = |all: i32| read(unsafe { kid_say_trim(caller, text.as_ptr(), text.len(), pool.as_ptr(), pool.len(), marks.as_ptr(), marks.len(), all) });
        assert_eq!(trim(0), (true, vec!["fact - how to go on".to_string()], vec![1, 0, 0, 0, 0]));
        assert_eq!(trim(0), (true, vec!["fact (said)".to_string()], vec![0, 1, (" - how to go on".len() - " (said)".len()) as i64, 0, 0]));
        assert_eq!(trim(1).1, vec!["fact - how to go on".to_string()]);
        kid_say_forget(caller);
        assert_eq!(trim(0).1, vec!["fact - how to go on".to_string()]);
        // SAFETY: each pointer with its own length.
        let plain = read(unsafe { kid_say_plain(text.as_ptr(), text.len(), pool.as_ptr(), pool.len(), marks.as_ptr(), marks.len()) });
        assert_eq!(plain.1, vec!["fact - how to go on".to_string()]);
        // three marks are no marks
        // SAFETY: each pointer with its own length.
        let short = read(unsafe { kid_say_trim(caller, text.as_ptr(), text.len(), pool.as_ptr(), pool.len(), marks.as_ptr(), 3, 0) });
        assert!(!short.0);
        // SAFETY: nothing is read through a null pointer.
        assert!(!read(unsafe { kid_say_trim(caller, std::ptr::null(), 0, std::ptr::null(), 0, std::ptr::null(), 0, 0) }).0);
    }

    #[test]
    fn the_same_changes_through_the_c_entry() {
        let (pool, pairs) = laid_out(&["corner top left", "none -> rounded 5 pt", "corner top right", "none -> rounded 5 pt", "fill", "\"A\" -> \"B\""]);
        // SAFETY: each pointer with its own length.
        let same = read(unsafe { kid_say_same(pool.as_ptr(), pool.len(), pairs.as_ptr(), pairs.len()) });
        assert_eq!(same.1, vec!["corner top left none -> rounded 5 pt (the same: corner top right)".to_string(), "fill \"A\" -> \"B\"".to_string()]);
        // SAFETY: nothing is read through a null pointer.
        assert_eq!(read(unsafe { kid_say_same(std::ptr::null(), 0, std::ptr::null(), 0) }), (true, vec![], vec![]));
    }
}
