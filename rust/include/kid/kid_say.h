/* kid_say.h - the C entry points of what an answer need not say again (rust/kid-answer, in kohaku_idmcp.lib): an
   explanation said once to each caller, and changes that say the same thing told as one (2026-12-20).

   An answer's text holds SPANS, written with four marks the plug-in chooses - strings that occur nowhere else in an
   answer: OPEN full CLOSE; OPEN full ALT brief CLOSE; and, to be known by a name instead of by its full text,
   OPEN name KEY full ... CLOSE. A span is said in full the first time a caller meets it and in its brief form (often
   nothing) after that, until the caller has made 40 more calls. Nothing outside a span is changed, but for the line a
   span left empty (it goes) and the blanks one left at a line's end. A mark out of place is dropped; a span the text
   ends in is closed there.

   The marks are passed as a pool and four KidSpan, in the order open, key, alt, close; each non-empty, none the
   beginning of another. Texts are UTF-8. Each answer is a KidAnswer (kid.h): kid_ok, kid_text, kid_ints, kid_free.
   What each caller was told is kept inside the library, behind a lock: any thread may ask. */

#ifndef KID_SAY_H
#define KID_SAY_H

#include "kid.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Text 0: the answer as this caller is to read it, no mark left. Whole numbers: the spans said in full, those said in
   brief, the bytes that saved, the spans a caller is never told in full (OPEN ! KEY full ALT brief CLOSE: the brief
   form each time), the lines folded into another (OPEN ~ KEY lines CLOSE: lines alike but for one whole number, one
   after another, on one line - "Rectangle 269-272"). all not 0: every span in full and nothing remembered (a test reads the same words
   whatever was said before). A "no" when the marks are not four. */
KidAnswer* kid_say_trim(uint64_t caller, const uint8_t* text, size_t size, const uint8_t* pool, size_t pool_size,
						const KidSpan* marks, size_t mark_count, int32_t all);

/* Text 0: the text with every span in full and no mark left - for what is no answer to a caller (a file, a window, a
   script). */
KidAnswer* kid_say_plain(const uint8_t* text, size_t size, const uint8_t* pool, size_t pool_size, const KidSpan* marks,
						 size_t mark_count);

/* After how many of a caller's calls an explanation it was given is said in full again. */
uint64_t kid_say_resay(void);

/* Text 0: the text with an object's id written one way - "u103 (id 259)", its Self in the snippet and the id a script
   reads, as "259"; and the frame named by its Self right after one, "in u112", as "in frame 274". Only a pair that is
   one number both ways is taken for one. A table's row that begins with a Self, a tab and a class id ("u15a", "0x6201")
   begins with the id. */
KidAnswer* kid_say_ids(const uint8_t* text, size_t size);

/* Everything said to this caller is forgotten: its next answers explain again. */
void kid_say_forget(uint64_t caller);

/* Changes of one thing as the lines to say. The spans come in pairs - a name, then what changed ("stroke weight",
   "1 pt -> 3 pt"). The texts: one line a change, "name change", and the names that changed alike on one line -
   "corner top left none -> rounded (the same: corner top right, ...)" - where that is the shorter way to say it, a line
   where its first name stood. */
KidAnswer* kid_say_same(const uint8_t* pool, size_t pool_size, const KidSpan* pairs, size_t count);

#ifdef __cplusplus
}
#endif

#endif /* KID_SAY_H */
