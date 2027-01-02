/* R.S. Sport instrument numerals. Native coverage, no allocation. */
#include "sport_masks.h"
enum { SP_FACE_N = 14 };
static int dash_sport_digits(void) {
  return pref.sport_numerals != 0;
}
/* Theme-adapted highlight colour for Sport numeral accents (e.g. clock :SS).
 * Laguna Silver uses its crimson needle role rather than pale silver-on-white. */
static u16 sp_accent_colour(void) {
  return ap_mode_id(&appearance, theme_resolved) == AP_LAGUNA
             ? appearance_role(AP_LINE, C_CYAN)
             : C_CYAN;
}
static void sp_mask(int x, int y, const struct SpGlyph *g, u16 ink) {
  const u8 *p = sp_masks + g->offset;
  for (int j = 0; j < g->h; j++)
    for (int i = 0; i < g->w; i++) {
      int k = j * g->w + i;
      int a = (p[k / 2] >> ((k & 1) * 4)) & 15;
      if (a)
        blend_pixel(x + i, y + j, ink, a);
    }
}
static int sp_is_num(char c) {
  return c >= '0' && c <= '9';
}
/* Only treat signs and separators as Sport numerals when bound to digits.
 * Keeps labels such as "ETA+" or "--" upright in the cabin font. */
static int sp_digit_at(const char *s, int i) {
  char c = s[i];
  if (sp_is_num(c))
    return c - '0';
  if (c == '.')
    return (i > 0 && sp_is_num(s[i - 1])) || sp_is_num(s[i + 1]) ? 10 : -1;
  if (c == ':')
    return (i > 0 && sp_is_num(s[i - 1])) || sp_is_num(s[i + 1]) ? 11 : -1;
  if (c == '-')
    return sp_is_num(s[i + 1]) ? 12 : -1;
  if (c == '+')
    return sp_is_num(s[i + 1]) ? 13 : -1;
  return -1;
}
static int sp_has_digits(const char *s) {
  if (!s)
    return 0;
  for (; *s; ++s)
    if (sp_is_num(*s))
      return 1;
  return 0;
}
/* Numeric runs use the R.S. face even in compound readings such as
 * "ETA+ 13:10", "~14°C" and "1h 08m". Prefix captions centre vertically;
 * unit suffixes and mid-units align cleanly on the numeral baseline.
 * Face -1 is the small optical size (12 px) for seconds and compact rows. */
static int sp_reading_run(int x, int y, int face, const char *s, u16 ink, int draw) {
  const struct SpGlyph *set = sp_glyphs + (face < 0 ? 5 : face) * SP_FACE_N;
  int h = set->h, unit = face < 0 ? 0 : face == 0 ? 1 : 3;
  int pen = 0, number = 0, had_number = 0, i = 0;
  while (s[i]) {
    int digit = sp_digit_at(s, i);
    if (digit >= 0) {
      if (draw)
        sp_mask(x + pen, y, set + digit, ink);
      pen += set[digit].advance;
      number = 1;
      had_number = 1;
      i++;
      continue;
    }
    if (number)
      pen += h / 10 + 1;
    number = 0;
    char text[64];
    int count = 0;
    do {
      if (count >= 63)
        return W + 1;
      text[count++] = s[i++];
    } while (s[i] && sp_digit_at(s, i) < 0);
    text[count] = 0;
    int size = width(text, unit);
    if (draw) {
      struct Ink a = *ink_bounds(text, unit);
      int deg_only = text[0] == (char)0xc2 && text[1] == (char)0xb0 && !text[2];
      int offset = deg_only ? 1 : had_number ? h - a.h : (h - a.h) / 2;
      label(x + pen, y + offset - a.t, unit, text, ink, 0);
    }
    pen += size;
    if (s[i] && text[count - 1] != ' ')
      pen += 2;
  }
  return pen + (number ? h / 14 + 1 : 0);
}
static int sp_reading_width(const char *s, int face) {
  return sp_reading_run(0, 0, face, s, 0, 0);
}
static int sp_reading(int x, int y, int w, int h, int face, const char *s, u16 ink, int align) {
  if (!sp_has_digits(s) || w <= 0 || h < 12)
    return 0;
  for (; face >= -1; face--) {
    int size = sp_glyphs[(face < 0 ? 5 : face) * SP_FACE_N].h;
    if (size > h)
      continue;
    int span = sp_reading_width(s, face);
    if (span > w)
      continue;
    int offset = align < 0 ? 0 : align > 0 ? w - span : (w - span) / 2;
    sp_reading_run(x + offset, y + (h - size) / 2, face, s, ink, 1);
    return 1;
  }
  return 0;
}
/* Pure digit display for Dashboard Only and map speedometers.
 * Returns the right edge of the drawn digits for unit caption placement. */
static int sp_speed_digits(int x, int cy, const char *s, int room, int h, int max_face, u16 ink) {
  int n = 0;
  while (s[n] && sp_is_num(s[n]))
    n++;
  if (!n || room <= 0 || h < 12)
    return x + room;
  int face = max_face;
  if (face > 4)
    face = 4;
  int size = 0, height = 0;
  for (; face >= 0; face--) {
    const struct SpGlyph *set = sp_glyphs + face * SP_FACE_N;
    height = set->h;
    size = height / 14 + 1;
    for (int i = 0; i < n; i++)
      size += set[s[i] - '0'].advance;
    if (size <= room && height <= h)
      break;
  }
  if (face < 0)
    return x + room;
  const struct SpGlyph *set = sp_glyphs + face * SP_FACE_N;
  int pen = x + (room - size) / 2, top = cy - height / 2;
  for (int i = 0; i < n; i++) {
    const struct SpGlyph *g = set + (s[i] - '0');
    sp_mask(pen, top, g, ink);
    pen += g->advance;
  }
  return pen + height / 14 + 1;
}
