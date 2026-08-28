// flipdot_font.h — 5x7 dot-matrix font for the departure-board clock face.
//
// Ported verbatim from the desktop prototype's flipdot_font.py (the classic
// 5x7 LCD/LED-matrix font). Each glyph is 5 column bitmasks, left to right;
// bit 0 is the top row, bits 0..6 the seven rows.
//
// The degree sign is mapped to ASCII '~' and the middle dot to ASCII '`'
// so callers can stay in plain char strings (the info-row builder emits
// "72~F" for "72°F").

#pragma once

#include <cstdint>

namespace flipdot {

constexpr int COLS = 5;
constexpr int ROWS = 7;

// Returns a pointer to 5 column bytes; an all-zero glyph for anything
// not in the table. Case-insensitive.
const uint8_t* glyph(char c);

}  // namespace flipdot
