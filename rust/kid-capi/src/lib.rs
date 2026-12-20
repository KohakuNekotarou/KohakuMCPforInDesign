//! The C entry points of Kohaku MCP for Adobe InDesign's Rust parts, which the plug-in calls: the PDF reader's here
//! (`include/kid/kid_pdf.h`), the SVG reader's in the module svg (`include/kid/kid_svg.h`).
//!
//! A panic inside the library is caught at the entry point and reported as a "no": nothing unwinds into the caller, and
//! the default panic message (written to a console the plug-in does not have) is switched off. The unsafe code is the
//! boundary itself: reading the caller's pointers and handing pointers into an answer back.
//!
//! The small parts' answer (`include/kid/kid.h`) is kid-ffi's since 2026-11-25 and reaches this library from there.

use std::ffi::{OsString, c_char, c_int};
use std::os::windows::ffi::OsStringExt;
use std::panic::{self, AssertUnwindSafe};
use std::path::PathBuf;

use kid_pdf::{BOX_COUNT, PageBoxes, SourcePage};

pub use kid_ffi::answer;
pub(crate) use kid_ffi::{bytes_arg, put, quiet_panics};

pub mod aki;
pub mod curve;
pub mod draw;
pub mod formula;
pub mod glyphs;
pub mod index;
pub mod plugcfg;
pub mod repeat;
pub mod ruby;
pub mod say;
pub mod spatial;
pub mod svg;
pub mod tables;
pub mod xpath;

/// What a question came to. One of the payloads is filled on a "yes"; `why` on a "no".
#[derive(Default)]
pub struct KidPdfAnswer {
    ok: bool,
    why: String,
    count: i32,
    boxes: Option<PageBoxes>,
    sources: Vec<SourcePage>,
    bytes: Vec<u8>,
}

/// `KidPdfBoxes` of kid_pdf.h.
#[repr(C)]
pub struct KidPdfBoxes {
    stated: [u8; BOX_COUNT],
    boxes: [[f64; 4]; BOX_COUNT],
    rotate: i32,
    user_unit: f64,
}

/// Runs a question and boxes its answer for the caller; a panic in it is a "no".
fn answered(work: impl FnOnce() -> Result<KidPdfAnswer, String>) -> *mut KidPdfAnswer {
    quiet_panics();
    let outcome = panic::catch_unwind(AssertUnwindSafe(work))
        .unwrap_or_else(|_| Err("an internal error of the PDF reader stopped the work".to_owned()));
    let answer = match outcome {
        Ok(mut answer) => {
            answer.ok = true;
            answer
        }
        Err(why) => KidPdfAnswer { why, ..KidPdfAnswer::default() },
    };
    Box::into_raw(Box::new(answer))
}

/// The caller's path.
///
/// # Safety
/// path must be null or point to path_len readable UTF-16 code units that stay valid during the call.
unsafe fn path_arg(path: *const u16, path_len: usize) -> PathBuf {
    if path.is_null() || path_len == 0 {
        return PathBuf::new();
    }
    // SAFETY: path is not null and, by the contract above, path_len code units long.
    let units = unsafe { std::slice::from_raw_parts(path, path_len) };
    PathBuf::from(OsString::from_wide(units))
}

/// The answer behind a caller's pointer.
///
/// # Safety
/// answer must be null or an answer this library returned and not yet given back.
unsafe fn answer_arg<'a>(answer: *const KidPdfAnswer) -> Option<&'a KidPdfAnswer> {
    // SAFETY: by the contract above, answer is null or points to a live KidPdfAnswer.
    unsafe { answer.as_ref() }
}

fn count_answer(count: i32) -> KidPdfAnswer {
    KidPdfAnswer { count, ..KidPdfAnswer::default() }
}

fn boxes_answer(boxes: PageBoxes) -> KidPdfAnswer {
    KidPdfAnswer { boxes: Some(boxes), ..KidPdfAnswer::default() }
}

fn sources_answer(sources: Vec<SourcePage>) -> KidPdfAnswer {
    KidPdfAnswer { sources, ..KidPdfAnswer::default() }
}

fn bytes_answer(bytes: Vec<u8>) -> KidPdfAnswer {
    KidPdfAnswer { bytes, ..KidPdfAnswer::default() }
}

/// How many pages the PDF in memory has.
///
/// # Safety
/// data must be null or point to size readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_page_count(data: *const u8, size: usize) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let data = unsafe { bytes_arg(data, size) };
    answered(|| kid_pdf::page_count(data).map(count_answer))
}

/// How many pages the PDF at path has.
///
/// # Safety
/// path must be null or point to path_len readable UTF-16 code units.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_page_count_file(path: *const u16, path_len: usize) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let path = unsafe { path_arg(path, path_len) };
    answered(|| kid_pdf::page_count_file(&path).map(count_answer))
}

/// The boxes of one page (from 1) of the PDF in memory.
///
/// # Safety
/// data must be null or point to size readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_page_boxes(data: *const u8, size: usize, page: i32) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let data = unsafe { bytes_arg(data, size) };
    answered(|| kid_pdf::page_boxes(data, page).map(boxes_answer))
}

/// The boxes of one page (from 1) of the PDF at path.
///
/// # Safety
/// path must be null or point to path_len readable UTF-16 code units.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_page_boxes_file(path: *const u16, path_len: usize, page: i32) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let path = unsafe { path_arg(path, path_len) };
    answered(|| kid_pdf::page_boxes_file(&path, page).map(boxes_answer))
}

/// InDesign's record of every page of the PDF in memory.
///
/// # Safety
/// data must be null or point to size readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_source_pages(data: *const u8, size: usize) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let data = unsafe { bytes_arg(data, size) };
    answered(|| kid_pdf::source_pages(data).map(sources_answer))
}

/// InDesign's record of every page of the PDF at path.
///
/// # Safety
/// path must be null or point to path_len readable UTF-16 code units.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_source_pages_file(path: *const u16, path_len: usize) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let path = unsafe { path_arg(path, path_len) };
    answered(|| kid_pdf::source_pages_file(&path).map(sources_answer))
}

/// Inflates the zlib stream in memory.
///
/// # Safety
/// data must be null or point to size readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_inflate(data: *const u8, size: usize, max_out: usize) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let data = unsafe { bytes_arg(data, size) };
    answered(|| kid_pdf::inflate(data, max_out).map(bytes_answer))
}

/// Inflates the zlib stream that begins at byte offset of the file at path.
///
/// # Safety
/// path must be null or point to path_len readable UTF-16 code units.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_inflate_file(
    path: *const u16,
    path_len: usize,
    offset: u64,
    length: u64,
    max_out: usize,
) -> *mut KidPdfAnswer {
    // SAFETY: passed on from the caller's contract.
    let path = unsafe { path_arg(path, path_len) };
    answered(|| kid_pdf::inflate_file(&path, offset, length, max_out).map(bytes_answer))
}

/// Whether the answer is a "yes".
///
/// # Safety
/// answer must be null or an answer this library returned and not yet given back.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_ok(answer: *const KidPdfAnswer) -> c_int {
    // SAFETY: passed on from the caller's contract.
    c_int::from(unsafe { answer_arg(answer) }.is_some_and(|a| a.ok))
}

/// The reason of a "no": UTF-8, len bytes, not terminated; the answer owns it.
///
/// # Safety
/// answer as for kid_pdf_ok; text and len must each be null or writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_why(answer: *const KidPdfAnswer, text: *mut *const c_char, len: *mut usize) {
    // SAFETY: passed on from the caller's contract.
    unsafe {
        let why = answer_arg(answer).map_or("", |a| a.why.as_str());
        put(text, why.as_ptr().cast::<c_char>());
        put(len, why.len());
    }
}

/// The number of pages (0 when the answer holds none).
///
/// # Safety
/// answer as for kid_pdf_ok.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_count(answer: *const KidPdfAnswer) -> i32 {
    // SAFETY: passed on from the caller's contract.
    unsafe { answer_arg(answer) }.map_or(0, |a| a.count)
}

/// The boxes of the page asked for, written to out (nothing stated, when the answer holds none).
///
/// # Safety
/// answer as for kid_pdf_ok; out must be null or point to a writable KidPdfBoxes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_boxes(answer: *const KidPdfAnswer, out: *mut KidPdfBoxes) {
    // SAFETY: passed on from the caller's contract.
    unsafe {
        let boxes = answer_arg(answer).and_then(|a| a.boxes).unwrap_or_default();
        put(
            out,
            KidPdfBoxes {
                stated: boxes.stated.map(u8::from),
                boxes: boxes.boxes,
                rotate: boxes.rotate,
                user_unit: boxes.user_unit,
            },
        );
    }
}

/// How many pages the record holds.
///
/// # Safety
/// answer as for kid_pdf_ok.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_sources(answer: *const KidPdfAnswer) -> usize {
    // SAFETY: passed on from the caller's contract.
    unsafe { answer_arg(answer) }.map_or(0, |a| a.sources.len())
}

/// One page's record (index from 0); past the last, everything is empty. The answer owns what is handed out.
///
/// # Safety
/// answer as for kid_pdf_ok; each of the other pointers must be null or writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_source(
    answer: *const KidPdfAnswer,
    index: usize,
    uids: *mut *const u32,
    uid_count: *mut usize,
    document_id: *mut *const c_char,
    document_id_len: *mut usize,
    original_id: *mut *const c_char,
    original_id_len: *mut usize,
) {
    static EMPTY: SourcePage =
        SourcePage { page_uids: Vec::new(), document_id: Vec::new(), original_document_id: Vec::new() };
    // SAFETY: passed on from the caller's contract.
    unsafe {
        let page = answer_arg(answer).and_then(|a| a.sources.get(index)).unwrap_or(&EMPTY);
        put(uids, page.page_uids.as_ptr());
        put(uid_count, page.page_uids.len());
        put(document_id, page.document_id.as_ptr().cast::<c_char>());
        put(document_id_len, page.document_id.len());
        put(original_id, page.original_document_id.as_ptr().cast::<c_char>());
        put(original_id_len, page.original_document_id.len());
    }
}

/// The bytes that came out of an inflate; the answer owns them.
///
/// # Safety
/// answer as for kid_pdf_ok; data and len must each be null or writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_bytes(answer: *const KidPdfAnswer, data: *mut *const u8, len: *mut usize) {
    // SAFETY: passed on from the caller's contract.
    unsafe {
        let bytes: &[u8] = answer_arg(answer).map_or(&[], |a| a.bytes.as_slice());
        put(data, bytes.as_ptr());
        put(len, bytes.len());
    }
}

/// Gives an answer back (null is fine).
///
/// # Safety
/// answer must be null or an answer this library returned and not yet given back.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_pdf_free(answer: *mut KidPdfAnswer) {
    if !answer.is_null() {
        // SAFETY: by the contract above, answer came from Box::into_raw in `answered` and is given back once.
        drop(unsafe { Box::from_raw(answer) });
    }
}
