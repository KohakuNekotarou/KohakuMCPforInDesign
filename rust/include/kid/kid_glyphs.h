/* kid_glyphs.h - the C entry points of what a composed line draws for its characters (rust/kid-glyphs, in kohaku_idmcp.lib):
   text.kesGlyphs and text.kesGlyphSubstitutions. The plug-in's KIDMCPGlyphRuns.cpp reads a run's glyphs from the wax and asks
   the font; these gather the glyphs into clusters and say what a cluster is.

   A character is a code point; a glyph is its ID in the run's font, below 0 where nothing is drawn. Nothing here throws. */

#ifndef KID_GLYPHS_H
#define KID_GLYPHS_H

#include "kid.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What a cluster is (kid_glyphs_classify). */
enum
{
	KID_GLYPH_OWN = 0,              /* the characters' own glyphs, or nothing a reader would ask about */
	KID_GLYPH_LIGATURE = 1,         /* several characters drawn as one glyph the font gives for them */
	KID_GLYPH_ALTERNATE = 2,        /* one character drawn with another glyph the font gives for it */
	KID_GLYPH_CASE = 3,             /* the glyph of the character's other case */
	KID_GLYPH_ID = 4,               /* a place holder that draws a glyph put in by its ID */
	KID_GLYPH_VARIATION = 5,        /* a character and its variation selector */
	KID_GLYPH_OTHER_CHARACTER = 6,  /* the own glyph of a character that is not these, no feature leading there */
	KID_GLYPH_UNEXPLAINED = 7,      /* a glyph no character owns and no feature gives for these characters */
	KID_GLYPH_COMPOSED = 8          /* characters drawn as the one glyph of what they compose to */
};

/* One run's glyphs gathered into what is drawn for which characters. gids, glyph_char_from and glyph_char_count: the run's
   glyph_count glyphs in order, each with the characters of the run the wax maps it to. chars, own, own_vertical: the run's
   char_count characters and each one's own glyph in the run's font, set horizontally and vertically. space: the font's space
   glyph. The answer: yes with four whole numbers a cluster, in order - char_from, char_count, glyph_from, glyph_count. A
   ligature of a run that keeps one glyph for one character takes the place holders after it in (they are not counted
   among its glyphs). */
KidAnswer* kid_glyphs_clusters(const int32_t* gids, const uint32_t* glyph_char_from, const uint32_t* glyph_char_count, size_t glyph_count,
                               const uint32_t* chars, const int32_t* own, const int32_t* own_vertical, size_t char_count, int32_t space);

/* 1 when a cluster has nothing to tell - nothing drawn, white space, every character its own glyph - and the font need not
   be asked about it. */
int kid_glyphs_is_plain(const uint32_t* chars, const int32_t* own, const int32_t* own_vertical, size_t char_count,
                        const int32_t* glyphs, size_t glyph_count);

/* 1 when every one of the characters is unseen and no variation selector - a discretionary hyphen, a zero width space:
   they draw nothing and are no part of a glyph beside them. 0 otherwise, and for no character. */
int kid_glyphs_all_aside(const uint32_t* chars, size_t char_count);

typedef struct KidGlyphPlace
{
	const uint32_t* chars;          size_t char_count;      /* the characters */
	const uint32_t* chars_kd;       size_t chars_kd_count;  /* their compatibility decomposition (NFKD) */
	const int32_t*  glyphs;         size_t glyph_count;     /* the glyphs drawn for them */
	const int32_t*  own;                                    /* char_count: each character's own glyph */
	const int32_t*  own_vertical;                           /* char_count: and set vertically */
	const uint32_t* owners;                                 /* glyph_count: the character each glyph is the own glyph of, 0 none */
	const uint32_t* owners_kd;      size_t owners_kd_count; /* the NFKD of the owners in order; none when one glyph has no owner */
	const uint32_t* access_chars;                           /* every access's characters, one access after another */
	const uint32_t* access_lengths;                         /* access_count: how many characters each access has */
	const uint8_t*  access_aalt;                            /* access_count: 1 when only the aalt feature leads there */
	size_t          access_count;                           /* how the font reaches the glyph, when one glyph is drawn */
	uint8_t         canonical;                              /* 1 when the owners are the characters by canonical equivalence (NFD) */
} KidGlyphPlace;

/* What the cluster is: one of KID_GLYPH_..., with the index of the access that says so written to access (-1: none).
   -1 when the place or one of its lists is missing, or on an internal fault. */
int32_t kid_glyphs_classify(const KidGlyphPlace* place, int32_t* access);

#ifdef __cplusplus
}
#endif

#endif /* KID_GLYPHS_H */
