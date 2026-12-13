// SPDX-License-Identifier: Apache-2.0
// reply "emotion" for the speaking face. No Arduino; host-tested (test/test_emotion.cpp).
// The device receives NO reply text today (WS: tts_start + audio + tts_end; HTTP: audio/wav + X-Sarandip-Led/-Audio-Ms/-Follow-Up). So the trigger is
// a tag from the server, or, if the server ever sends a short caption, a keyword match on it:
//   WS  {"type":"emotion","value":"happy"[,"ms":4000]}      HTTP header  X-Sarandip-Emotion: happy
//   WS  tts_start with "emotion":"happy" (or "mood")        tts_start with "text"/"caption": scanned for thanks / laughter keywords
#pragma once
#include <stdint.h>
#include <string.h>

enum { EMO_NONE = 0, EMO_HAPPY = 1 };

// lower-case ASCII; Latin-1 capitals in UTF-8 (C3 80..9E) become their lower-case pair; accents are kept (needles carry them).
static inline void emoFoldNext(const char *&p, unsigned char &a, unsigned char &b) {   // a (b) = folded byte(s); b = 0 for single-byte
  unsigned char c = (unsigned char)*p++; b = 0;
  if (c >= 'A' && c <= 'Z') { a = (unsigned char)(c + 32); return; }
  if (c == 0xC3 && *p) { unsigned char d = (unsigned char)*p++; if (d >= 0x80 && d <= 0x9E && d != 0x97) d = (unsigned char)(d + 32); a = c; b = d; return; }
  a = c;
}
// case-insensitive substring search (needle already lower-case, UTF-8)
static inline bool emoHas(const char *text, const char *needle) {
  if (!text || !*needle) return false;
  for (const char *s = text; *s; ) {
    const char *p = s, *q = needle; bool ok = true;
    while (*q) {
      if (!*p) { ok = false; break; }
      unsigned char a, b; emoFoldNext(p, a, b);
      if ((unsigned char)*q != a) { ok = false; break; }
      q++;
      if (b) { if ((unsigned char)*q != b) { ok = false; break; } q++; }
    }
    if (ok) return true;
    unsigned char a, b; emoFoldNext(s, a, b);   // advance one (folded) character
  }
  return false;
}
static inline int emoFromTag(const char *v) {
  if (!v || !*v) return EMO_NONE;
  static const char *const tags[] = {"happy", "smile", "laugh", "joy", "grateful", "thanks", "glad", "amused", "feliz", "riso", "alegre"};
  for (const char *t : tags) if (emoHas(v, t)) return EMO_HAPPY;
  return EMO_NONE;
}
static inline int emoFromText(const char *text) {
  if (!text || !*text) return EMO_NONE;
  static const char *const kw[] = {"obrigad", "valeu", "de nada", "haha", "kkk", "rsrs", "que bom", "\xC3\xB3timo", "otimo", "com prazer", "adorei", "parab\xC3\xA9ns", "parabens",
                                   "thank", "you're welcome", "you\xE2\x80\x99re welcome", "glad", "awesome", "lol"};
  for (const char *k : kw) if (emoHas(text, k)) return EMO_HAPPY;
  return EMO_NONE;
}
