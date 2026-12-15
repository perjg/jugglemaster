#include "sheet.h"

#include <adwaita.h>
#include <glibmm/markup.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/json.h"
#include "jm_capi.h"
#include "jm_core.h"
#include "model.h"
#include "qrcodegen.hpp"
#include "strings.h"

namespace {
// The dialog's size, as the Mac app's sheet (PatternSheetScreen)
constexpr int kDialogWidth = 720;
constexpr int kDialogHeight = 620;
// The QR code beside the link, and its white margin
constexpr int kQrSize = 80;
constexpr int kQrPadding = 8;
// The most the link beside the QR code takes before it scrolls
constexpr int kFooterHeight = 120;
// Paper: A4's margin in points, the printed QR code's size and the text's size (PatternSheetContent with print)
constexpr double kPageMargin = 40;
constexpr double kPrintQrSize = 96;
constexpr double kPrintTextSize = 11;

// The throws a juggler makes and the passers' words for them (jm_get_pattern_sheet; Apple: PatternSheet)
struct Throw {
  // Beats in the air: "4.5", "3", "4x"
  std::string value;
  bool pass = false;
  // The catcher's letter, with more than two jugglers
  std::string to;
  // "X" to the partner's same hand, "||" to the other hand, "" for a self
  std::string mark;
  // The passers' name: "zap", "single", "heff"; "" when it has none
  std::string word;
};
// One hand's throws at a moment: several for a multiplex, none for a 0
using Hand = std::vector<Throw>;
// The hands that throw at a moment: two for a juggler whose hands throw together
using Beat = std::vector<Hand>;

struct Row {
  // Objects in the left and right hand before the first throw
  int left = 0;
  int right = 0;
  // Hands that make the first throw: 1 right, 2 left, 3 both
  int first = 0;
  std::vector<Beat> beats;
};

struct Sheet {
  int jugglers = 0;
  int objects = 0;
  int period = 0;
  std::vector<Row> rows;
};

// What the sheet shows, read from the engine when it opens (Apple: PatternSheetSource)
struct Source {
  std::string name;
  std::string site;
  std::string url;
  Sheet sheet;
  // The causal diagram's pattern (jm_get_diagram), its period, jugglers and rows
  std::string diagram;
  double period = 0;
  int diagram_jugglers = 1;
  int diagram_rows = 1;
  // Per juggler, the colour its body is drawn in; none when the jugglers are not coloured
  std::vector<std::optional<int>> juggler_colors;
};

jmcore::Json parse(const char* text) {
  jmcore::Json value;
  jmcore::ParseJson(text ? text : "null", &value);
  return value;
}

const std::vector<jmcore::Json>& items(const jmcore::Json& value, const char* key) {
  static const std::vector<jmcore::Json> none;
  const jmcore::Json* list = value.get(key);
  return list && list->kind == jmcore::Json::Array ? list->items : none;
}

std::optional<Sheet> parse_sheet(const char* text) {
  const jmcore::Json json = parse(text);
  Sheet sheet;
  sheet.jugglers = static_cast<int>(json.num("jugglers"));
  sheet.objects = static_cast<int>(json.num("objects"));
  sheet.period = static_cast<int>(json.num("period"));
  for (const jmcore::Json& row_json : items(json, "rows")) {
    Row row;
    const auto& start = items(row_json, "start");
    if (start.size() == 2) {
      row.left = static_cast<int>(start[0].n);
      row.right = static_cast<int>(start[1].n);
    }
    row.first = static_cast<int>(row_json.num("first"));
    for (const jmcore::Json& beat_json : items(row_json, "beats")) {
      Beat beat;
      for (const jmcore::Json& hand_json : beat_json.items) {
        Hand hand;
        for (const jmcore::Json& t : hand_json.items) {
          hand.push_back({t.str("v"), t.num("p") != 0, t.str("to"), t.str("m"), t.str("w")});
        }
        beat.push_back(std::move(hand));
      }
      row.beats.push_back(std::move(beat));
    }
    sheet.rows.push_back(std::move(row));
  }
  if (sheet.rows.empty() || sheet.jugglers < 1) return std::nullopt;
  return sheet;
}

std::optional<Source> read_source(const Model& model) {
  if (!model.is_started()) return std::nullopt;
  auto sheet = parse_sheet(jm_get_pattern_sheet());
  const std::string diagram = jm_get_diagram();
  const jmcore::Json parsed = parse(diagram.c_str());
  if (!sheet || items(parsed, "throws").empty() || parsed.num("period") <= 0) return std::nullopt;
  Source source;
  source.name = jm_get_pattern_name();
  source.site = jm_get_site();
  source.url = model.share_link();
  source.sheet = std::move(*sheet);
  source.diagram = diagram;
  source.period = parsed.num("period");
  source.diagram_jugglers = std::max(1, static_cast<int>(parsed.num("jugglers", 1)));
  source.diagram_rows = source.diagram_jugglers;
  for (const jmcore::Json& sync : items(parsed, "sync")) source.diagram_rows += sync.kind == jmcore::Json::Bool && sync.b;
  for (int j = 0; j < source.sheet.jugglers; ++j) {
    source.juggler_colors.push_back(model.flag("colorJugglers") ? std::optional<int>(jm_get_juggler_color(j))
                                                                : std::nullopt);
  }
  return source;
}

// MARK: Text

std::string letter(int juggler) { return std::string(1, static_cast<char>('A' + juggler)); }

bool passing(const Sheet& sheet) { return sheet.jugglers > 1; }

// "3 objects · 2 jugglers · period 3"
std::string facts(const Sheet& sheet) {
  std::string text = str::sheetObjects(sheet.objects);
  if (passing(sheet)) text += " · " + str::sheetJugglers(sheet.jugglers);
  return text + " · " + str::sheetPeriod(sheet.period);
}

// Who throws first: "A starts with the right hand", or for one juggler "Start with the right hand"
std::string start_text(const Sheet& sheet) {
  const auto hands = [](int first) -> std::string {
    return first == 3 ? str::sheetBothHands() : first == 2 ? str::sheetLeftHand() : str::sheetRightHand();
  };
  if (!passing(sheet)) return str::sheetStartSolo(hands(sheet.rows[0].first));
  std::vector<std::pair<int, std::vector<std::string>>> groups;
  for (size_t j = 0; j < sheet.rows.size(); ++j) {
    const int first = sheet.rows[j].first;
    if (first == 0) continue;
    const auto group = std::find_if(groups.begin(), groups.end(), [first](const auto& g) { return g.first == first; });
    if (group != groups.end()) group->second.push_back(letter(static_cast<int>(j)));
    else groups.push_back({first, {letter(static_cast<int>(j))}});
  }
  std::string text;
  for (const auto& [first, who] : groups) {
    std::string names = who.front();
    if (who.size() > 1) {
      std::string list;
      for (size_t i = 0; i + 1 < who.size(); ++i) list += (i > 0 ? ", " : "") + who[i];
      names = str::sheetAnd(list, who.back());
    }
    text += (text.empty() ? "" : ". ") + str::sheetStarts(names, who.size() > 1, hands(first));
  }
  return text;
}

// A beat's throws, each from `part`: "3", "[3/3p]", "(4,2x)", and "0" for an empty hand
template <typename Part>
std::string beat_text(const Beat& beat, Part part) {
  const auto hand = [&](const Hand& throws) {
    if (throws.empty()) return std::string("0");
    if (throws.size() == 1) return part(throws[0]);
    std::string text = "[";
    for (size_t i = 0; i < throws.size(); ++i) text += (i > 0 ? "/" : "") + part(throws[i]);
    return text + "]";
  };
  if (beat.size() == 1) return hand(beat[0]);
  std::string text = "(";
  for (size_t i = 0; i < beat.size(); ++i) text += (i > 0 ? "," : "") + hand(beat[i]);
  return text + ")";
}

// The throws as Pango markup, the catcher and pass mark lowered and smaller: "4.5pₓ"
std::string throws_markup(const Row& row) {
  std::string markup;
  for (size_t k = 0; k < row.beats.size(); ++k) {
    if (k > 0) markup += "  ";
    markup += beat_text(row.beats[k], [](const Throw& t) {
      std::string text = Glib::Markup::escape_text(t.value + (t.pass ? "p" : ""));
      if (!t.to.empty() || !t.mark.empty()) {
        text += "<span size=\"75%\" rise=\"-3072\">" + Glib::Markup::escape_text(t.to + t.mark) + "</span>";
      }
      return text;
    });
  }
  return markup;
}

// The passers' words for the throws, a throw without one by its value
std::string words_text(const Row& row) {
  std::string text;
  for (size_t k = 0; k < row.beats.size(); ++k) {
    if (k > 0) text += "  ";
    text += beat_text(row.beats[k], [](const Throw& t) { return t.word.empty() ? t.value : t.word; });
  }
  return text;
}

template <typename Pick>
std::set<std::string> all_of(const Sheet& sheet, Pick pick) {
  std::set<std::string> found;
  for (const Row& row : sheet.rows) {
    for (const Beat& beat : row.beats) {
      for (const Hand& hand : beat) {
        for (const Throw& t : hand) found.insert(pick(t));
      }
    }
  }
  return found;
}

// The pass marks the sheet uses, "X" before "||"
std::vector<std::string> used_marks(const Sheet& sheet) {
  const auto used = all_of(sheet, [](const Throw& t) { return t.mark; });
  std::vector<std::string> marks;
  for (const char* mark : {"X", "||"}) {
    if (used.count(mark)) marks.push_back(mark);
  }
  return marks;
}

// The words a passing sheet uses, in the order passers learn them
std::vector<std::string> used_words(const Sheet& sheet) {
  std::vector<std::string> words;
  if (!passing(sheet)) return words;
  const auto used = all_of(sheet, [](const Throw& t) { return t.word; });
  for (const char* word : {"zip", "flip", "zap", "self", "single", "heff", "double", "trelf", "triple"}) {
    if (used.count(word) && str::sheetWord(word)) words.push_back(word);
  }
  return words;
}

// The legend's rows: each mark and word with what it means
std::vector<std::pair<std::string, std::string>> legend(const Sheet& sheet) {
  std::vector<std::pair<std::string, std::string>> rows;
  for (const std::string& mark : used_marks(sheet)) {
    rows.push_back({mark, mark == "X" ? str::sheetCrossing() : str::sheetStraight()});
  }
  for (const std::string& word : used_words(sheet)) rows.push_back({word, str::sheetWord(word)});
  return rows;
}

// MARK: Drawing

struct Rgba {
  double r = 0, g = 0, b = 0, a = 1;
  Rgba with_alpha(double alpha) const { return {r, g, b, a * alpha}; }
};

Rgba rgb(int value) { return {((value >> 16) & 0xff) / 255.0, ((value >> 8) & 0xff) / 255.0, (value & 0xff) / 255.0, 1}; }

void set(cairo_t* cr, const Rgba& c) { cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a); }

std::string color_markup(const Rgba& c) {
  char text[8];
  std::snprintf(text, sizeof text, "#%02x%02x%02x", static_cast<unsigned>(std::lround(c.r * 255)),
                static_cast<unsigned>(std::lround(c.g * 255)), static_cast<unsigned>(std::lround(c.b * 255)));
  return text;
}

// Breaks a link or site anywhere without adding hyphens; the caller owns the list
PangoAttrList* unhyphenated() {
  PangoAttrList* attributes = pango_attr_list_new();
  pango_attr_list_insert(attributes, pango_attr_insert_hyphens_new(FALSE));
  return attributes;
}

// A layout of text (or markup) in the sans or monospace font at `size` cairo units, wrapped at `wrap` when given
PangoLayout* text_layout(cairo_t* cr, const std::string& text, bool mono, double size, bool bold = false,
                         bool markup = false, double wrap = -1, PangoWrapMode wrap_mode = PANGO_WRAP_WORD_CHAR) {
  PangoLayout* layout = pango_cairo_create_layout(cr);
  PangoFontDescription* font = pango_font_description_from_string(mono ? "Monospace" : "Sans");
  pango_font_description_set_absolute_size(font, size * PANGO_SCALE);
  if (bold) pango_font_description_set_weight(font, PANGO_WEIGHT_BOLD);
  pango_layout_set_font_description(layout, font);
  pango_font_description_free(font);
  if (markup) pango_layout_set_markup(layout, text.c_str(), -1);
  else pango_layout_set_text(layout, text.c_str(), -1);
  if (wrap > 0) {
    pango_layout_set_width(layout, static_cast<int>(wrap * PANGO_SCALE));
    pango_layout_set_wrap(layout, wrap_mode);
    if (wrap_mode == PANGO_WRAP_CHAR) {
      PangoAttrList* attributes = unhyphenated();
      pango_layout_set_attributes(layout, attributes);
      pango_attr_list_unref(attributes);
    }
  }
  return layout;
}

struct Size {
  double width = 0;
  double height = 0;
};

Size size_of(PangoLayout* layout) {
  int w = 0, h = 0;
  pango_layout_get_size(layout, &w, &h);
  return {static_cast<double>(w) / PANGO_SCALE, static_cast<double>(h) / PANGO_SCALE};
}

double baseline_of(PangoLayout* layout) { return static_cast<double>(pango_layout_get_baseline(layout)) / PANGO_SCALE; }

void show(cairo_t* cr, PangoLayout* layout, double x, double y, const Rgba& color) {
  set(cr, color);
  cairo_move_to(cr, x, y);
  pango_cairo_show_layout(cr, layout);
}

// The causal diagram's colours (SheetCausalDiagram.Colors)
struct DiagramColors {
  Rgba ink;
  Rgba rule;
  Rgba single;
  Rgba pass;
  std::vector<Rgba> jugglers;
};

// The narrowest width that leaves each beat room for its label (SheetCausalDiagram.minWidth)
double diagram_min_width(const Source& source) {
  const jmcore::Json timeline = parse(jm_layout_timeline(source.period, 1));
  return 42 + 40 * (timeline.num("before") + timeline.num("after"));
}

double diagram_height(const Source& source) { return 30 + 56 * source.diagram_rows; }

// The pattern's causal diagram from its first throw, still (SheetCausalDiagram.draw)
void draw_diagram(cairo_t* cr, const Source& source, double width, double height, const DiagramColors& colors) {
  const bool lettered = source.diagram_jugglers > 1;
  const double gutter = lettered ? 26 : 14;
  const double inset = gutter + 16;
  const double along = width - inset - 4;
  if (along <= 0) return;
  // "now" placed so that time 0 is at the left edge, then moved past the row labels
  const double before = parse(jm_layout_timeline(source.period, along)).num("before");
  const jmcore::Json layout =
      parse(jm_layout_diagram("causal", source.diagram.c_str(), nullptr, before, along, height));
  if (layout.kind != jmcore::Json::Object) return;
  const auto label = [cr](const std::string& text) { return text_layout(cr, text, true, 11); };
  const auto point = [](const jmcore::Json* p) { return p ? std::make_pair(p->num("x"), p->num("y")) : std::make_pair(0.0, 0.0); };

  cairo_save(cr);
  for (const jmcore::Json& row : items(layout, "rows")) {
    const double y = row.num("y");
    set(cr, colors.rule);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, gutter, y);
    cairo_line_to(cr, width, y);
    cairo_stroke(cr);
    double x = 3;
    if (lettered) {
      const int juggler = static_cast<int>(row.num("juggler"));
      const Rgba color = juggler >= 0 && juggler < static_cast<int>(colors.jugglers.size()) ? colors.jugglers[juggler]
                                                                                             : colors.ink;
      PangoLayout* text = label(letter(juggler));
      show(cr, text, x, y - size_of(text).height / 2, color);
      g_object_unref(text);
      x += 9;
    }
    const jmcore::Json* hand = row.get("hand");
    if (hand && hand->kind == jmcore::Json::Number) {
      PangoLayout* text = label(hand->n == 0 ? "R" : "L");
      show(cr, text, x, y - size_of(text).height / 2, colors.ink);
      g_object_unref(text);
    }
  }

  cairo_rectangle(cr, gutter, 0, width - gutter, height);
  cairo_clip(cr);
  for (const jmcore::Json& arrow : items(layout, "arrows")) {
    set(cr, arrow.flag("pass") ? colors.pass : colors.single);
    auto [fx, fy] = point(arrow.get("from"));
    auto [cx, cy] = point(arrow.get("control"));
    auto [tx, ty] = point(arrow.get("to"));
    fx += inset;
    cx += inset;
    tx += inset;
    cairo_move_to(cr, fx, fy);
    cairo_curve_to(cr, fx + 2.0 / 3 * (cx - fx), fy + 2.0 / 3 * (cy - fy), tx + 2.0 / 3 * (cx - tx),
                   ty + 2.0 / 3 * (cy - ty), tx, ty);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    // the head points along the curve's last direction and stops short of the node
    const double angle = std::atan2(ty - cy, tx - cx);
    const double tip_x = tx - 4 * std::cos(angle);
    const double tip_y = ty - 4 * std::sin(angle);
    cairo_move_to(cr, tip_x, tip_y);
    for (double side : {-0.4, 0.4}) {
      cairo_line_to(cr, tip_x - 7 * std::cos(angle + side), tip_y - 7 * std::sin(angle + side));
    }
    cairo_close_path(cr);
    cairo_fill(cr);
  }
  for (const jmcore::Json& node : items(layout, "nodes")) {
    auto [x, y] = point(node.get("at"));
    set(cr, colors.ink);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + inset, y, 2.5, 0, 2 * M_PI);
    cairo_fill(cr);
    // labels away from the arrows between jugglers: above the rows in the top half, below in the bottom half
    const double side = lettered ? (y < height / 2 ? -1 : 1) : node.num("labelSide");
    PangoLayout* text = label(node.str("label"));
    const Size size = size_of(text);
    show(cr, text, x + inset - size.width / 2, y + side * 10 - size.height / 2, colors.ink);
    g_object_unref(text);
  }
  cairo_restore(cr);
}

// The link as a QR code, `size` units square at (x, y), black on white
void draw_qr(cairo_t* cr, const qrcodegen::QrCode& qr, double x, double y, double size) {
  const int modules = qr.getSize();
  const double module = size / modules;
  cairo_save(cr);
  cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);
  cairo_set_source_rgb(cr, 1, 1, 1);
  cairo_rectangle(cr, x, y, size, size);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, 0, 0, 0);
  for (int row = 0; row < modules; ++row) {
    for (int column = 0; column < modules; ++column) {
      if (qr.getModule(column, row)) cairo_rectangle(cr, x + column * module, y + row * module, module, module);
    }
  }
  cairo_fill(cr);
  cairo_restore(cr);
}

// None for a link too long for a QR code
std::optional<qrcodegen::QrCode> qr_code(const std::string& url) {
  try {
    return qrcodegen::QrCode::encodeText(url.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
  } catch (const qrcodegen::data_too_long&) {
    return std::nullopt;
  }
}

// MARK: Paper

// The sheet on paper, black on white with the QR code and link, `width` points wide; draws nothing when `draw` is
// off, to measure it. Its height.
double paint_paper(cairo_t* cr, const Source& source, double width, bool draw) {
  const Rgba ink{0, 0, 0, 1};
  const Rgba muted = rgb(0x525252);
  const double size = kPrintTextSize;
  const Sheet& sheet = source.sheet;
  std::vector<PangoLayout*> made;
  const auto layout = [&](const std::string& text, bool mono, double points, bool bold = false, bool markup = false,
                          double wrap = -1, PangoWrapMode mode = PANGO_WRAP_WORD_CHAR) {
    made.push_back(text_layout(cr, text, mono, points, bold, markup, wrap, mode));
    return made.back();
  };
  const auto put = [&](PangoLayout* text, double x, double y, const Rgba& color) {
    if (draw) show(cr, text, x, y, color);
  };

  // The name, site, facts and start, with the QR code and its hint beside them
  const auto qr = qr_code(source.url);
  PangoLayout* hint = layout(str::scanHint(), false, 8);
  const double qr_column = qr ? std::max(kPrintQrSize, size_of(hint).width) : -16;
  const double text_width = width - 16 - qr_column;
  double y = 0;
  const auto stack = [&](PangoLayout* text, const Rgba& color) {
    put(text, 0, y, color);
    y += size_of(text).height + 3;
  };
  stack(layout(source.name, false, 18, true, false, text_width), ink);
  if (source.site != source.name) stack(layout(source.site, true, 11, false, false, text_width, PANGO_WRAP_CHAR), ink);
  stack(layout(facts(sheet), true, size, false, false, text_width), muted);
  stack(layout(start_text(sheet), true, size, false, false, text_width), ink);
  y -= 3;
  if (qr) {
    if (draw) draw_qr(cr, *qr, width - qr_column + (qr_column - kPrintQrSize) / 2, 0, kPrintQrSize);
    put(hint, width - qr_column + (qr_column - size_of(hint).width) / 2, kPrintQrSize + 4, muted);
    y = std::max(y, kPrintQrSize + 4 + size_of(hint).height);
  }
  y += 12;

  // The table: a row per juggler, its cells on one baseline
  const bool pass = passing(sheet);
  std::vector<std::vector<std::pair<PangoLayout*, Rgba>>> table;
  std::vector<std::pair<PangoLayout*, Rgba>> header;
  if (pass) header.push_back({layout("", true, size), muted});
  header.push_back({layout(str::sheetStart(), true, size), muted});
  header.push_back({layout(str::sheetThrows(), true, size), muted});
  if (pass) header.push_back({layout(str::sheetWords(), true, size), muted});
  table.push_back(header);
  for (size_t j = 0; j < sheet.rows.size(); ++j) {
    const Row& row = sheet.rows[j];
    std::vector<std::pair<PangoLayout*, Rgba>> cells;
    if (pass) cells.push_back({layout(letter(static_cast<int>(j)), true, size, true), ink});
    cells.push_back({layout(std::to_string(row.left) + "|" + std::to_string(row.right), true, size), ink});
    cells.push_back({layout(throws_markup(row), true, size, false, true), ink});
    if (pass) cells.push_back({layout(words_text(row), false, size), ink});
    table.push_back(cells);
  }
  std::vector<double> columns(table.front().size(), 0);
  for (const auto& cells : table) {
    for (size_t c = 0; c < cells.size(); ++c) columns[c] = std::max(columns[c], size_of(cells[c].first).width);
  }
  // throws and words too wide for the page wrap between beats, each column sharing the room by its width
  const size_t throws_column = pass ? 2 : 1;
  double fixed = 14.0 * (columns.size() - 1);
  for (size_t c = 0; c < throws_column; ++c) fixed += columns[c];
  double wide = 0;
  for (size_t c = throws_column; c < columns.size(); ++c) wide += columns[c];
  if (fixed + wide > width && wide > 0) {
    const double room = std::max(width - fixed, 1.0);
    for (size_t c = throws_column; c < columns.size(); ++c) {
      columns[c] = room * columns[c] / wide;
      for (size_t r = 1; r < table.size(); ++r) {
        pango_layout_set_width(table[r][c].first, static_cast<int>(columns[c] * PANGO_SCALE));
        pango_layout_set_wrap(table[r][c].first, PANGO_WRAP_WORD);
      }
    }
  }
  for (const auto& cells : table) {
    double baseline = 0;
    for (const auto& cell : cells) baseline = std::max(baseline, baseline_of(cell.first));
    double x = 0;
    double bottom = 0;
    for (size_t c = 0; c < cells.size(); ++c) {
      const double top = baseline - baseline_of(cells[c].first);
      put(cells[c].first, x, y + top, cells[c].second);
      bottom = std::max(bottom, top + size_of(cells[c].first).height);
      x += columns[c] + 14;
    }
    y += bottom + 2;
  }
  y += 12 - 2;

  // The legend: what the marks and words mean
  const auto meanings = legend(sheet);
  if (!meanings.empty()) {
    std::vector<std::pair<PangoLayout*, PangoLayout*>> rows;
    double term_width = 0;
    for (const auto& [term, meaning] : meanings) {
      rows.push_back({layout(term, term == "X" || term == "||", size), layout(meaning, false, size)});
      term_width = std::max(term_width, size_of(rows.back().first).width);
    }
    for (const auto& [term, meaning] : rows) {
      put(term, 0, y, muted);
      put(meaning, term_width + 12, y, muted);
      y += std::max(size_of(term).height, size_of(meaning).height) + 1;
    }
    y += 12 - 1;
  }

  // The diagram, then the link
  const double height = diagram_height(source);
  if (draw) {
    DiagramColors colors{ink, rgb(0xbbbbbb), rgb(0x555555), rgb(0x0369a1), {}};
    colors.jugglers.assign(sheet.jugglers, ink);
    cairo_save(cr);
    cairo_translate(cr, 0, y);
    draw_diagram(cr, source, width, height, colors);
    cairo_restore(cr);
  }
  y += height + 12;
  PangoLayout* link = layout(source.url, true, 8, false, false, width, PANGO_WRAP_CHAR);
  put(link, 0, y, muted);
  y += size_of(link).height;

  for (PangoLayout* text : made) g_object_unref(text);
  return y;
}

// Prints the sheet on one page, scaled down to fit, through the print dialog
void print_sheet(GtkWindow* parent, const std::shared_ptr<const Source>& source) {
  GtkPrintOperation* operation = gtk_print_operation_new();
  gtk_print_operation_set_n_pages(operation, 1);
  gtk_print_operation_set_unit(operation, GTK_UNIT_POINTS);
  gtk_print_operation_set_use_full_page(operation, TRUE);
  gtk_print_operation_set_job_name(operation, source->name.c_str());
  GtkPageSetup* setup = gtk_page_setup_new();
  GtkPaperSize* a4 = gtk_paper_size_new(GTK_PAPER_NAME_A4);
  gtk_page_setup_set_paper_size(setup, a4);
  gtk_paper_size_free(a4);
  gtk_print_operation_set_default_page_setup(operation, setup);
  g_object_unref(setup);

  g_object_set_data_full(G_OBJECT(operation), "source", new std::shared_ptr<const Source>(source),
                         [](gpointer data) { delete static_cast<std::shared_ptr<const Source>*>(data); });
  g_signal_connect(operation, "draw-page",
                   G_CALLBACK(+[](GtkPrintOperation* operation, GtkPrintContext* context, int, gpointer) {
                     const auto& source =
                         **static_cast<std::shared_ptr<const Source>*>(g_object_get_data(G_OBJECT(operation), "source"));
                     cairo_t* cr = gtk_print_context_get_cairo_context(context);
                     const double width = gtk_print_context_get_width(context) - 2 * kPageMargin;
                     const double room = gtk_print_context_get_height(context) - 2 * kPageMargin;
                     const double height = paint_paper(cr, source, width, false);
                     const double scale = height > room ? room / height : 1;
                     cairo_translate(cr, kPageMargin, kPageMargin);
                     cairo_scale(cr, scale, scale);
                     paint_paper(cr, source, width, true);
                   }),
                   nullptr);

  GError* error = nullptr;
  const GtkPrintOperationResult result =
      gtk_print_operation_run(operation, GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG, parent, &error);
  if (result == GTK_PRINT_OPERATION_RESULT_ERROR) {
    std::cerr << "jmgtk: printing failed: " << (error ? error->message : "") << "\n";
    g_clear_error(&error);
  }
  g_object_unref(operation);
}

// MARK: Screen

GtkWidget* label(const std::string& text, std::initializer_list<const char*> classes, bool markup = false) {
  GtkWidget* label = gtk_label_new(nullptr);
  if (markup) gtk_label_set_markup(GTK_LABEL(label), text.c_str());
  else gtk_label_set_text(GTK_LABEL(label), text.c_str());
  gtk_label_set_xalign(GTK_LABEL(label), 0);
  for (const char* name : classes) gtk_widget_add_css_class(label, name);
  return label;
}

GtkWidget* wrapping(GtkWidget* label, PangoWrapMode mode = PANGO_WRAP_WORD_CHAR) {
  gtk_label_set_wrap(GTK_LABEL(label), TRUE);
  gtk_label_set_wrap_mode(GTK_LABEL(label), mode);
  if (mode == PANGO_WRAP_CHAR) {
    PangoAttrList* attributes = unhyphenated();
    gtk_label_set_attributes(GTK_LABEL(label), attributes);
    pango_attr_list_unref(attributes);
  }
  return label;
}

// Scrolls sideways when narrower than its child, as the Mac's sheet does for the table and diagram
GtkWidget* sideways(GtkWidget* child) {
  GtkWidget* scrolled = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
  gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scrolled), TRUE);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), child);
  return scrolled;
}

std::optional<Rgba> juggler_color(const Source& source, int juggler) {
  if (juggler < 0 || juggler >= static_cast<int>(source.juggler_colors.size())) return std::nullopt;
  const auto& color = source.juggler_colors[juggler];
  return color ? std::optional<Rgba>(rgb(*color)) : std::nullopt;
}

GtkWidget* table_grid(const Source& source) {
  const Sheet& sheet = source.sheet;
  const bool pass = passing(sheet);
  GtkWidget* grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(grid), 14);
  gtk_grid_set_row_spacing(GTK_GRID(grid), 2);
  int column = 0;
  const auto cell = [grid](GtkWidget* widget, int column, int row) {
    gtk_widget_set_valign(widget, GTK_ALIGN_BASELINE_FILL);
    gtk_grid_attach(GTK_GRID(grid), widget, column, row, 1, 1);
  };
  if (pass) column++;
  cell(label(str::sheetStart(), {"jm-sheet-mono", "dim-label"}), column++, 0);
  cell(label(str::sheetThrows(), {"jm-sheet-mono", "dim-label"}), column++, 0);
  if (pass) cell(label(str::sheetWords(), {"jm-sheet-mono", "dim-label"}), column, 0);
  for (size_t j = 0; j < sheet.rows.size(); ++j) {
    const Row& row = sheet.rows[j];
    const int line = static_cast<int>(j) + 1;
    column = 0;
    if (pass) {
      std::string text = "<b>" + letter(static_cast<int>(j)) + "</b>";
      if (const auto color = juggler_color(source, static_cast<int>(j))) {
        text = "<span foreground=\"" + color_markup(*color) + "\">" + text + "</span>";
      }
      cell(label(text, {"jm-sheet-mono"}, true), column++, line);
    }
    cell(label(std::to_string(row.left) + "|" + std::to_string(row.right), {"jm-sheet-mono"}), column++, line);
    cell(label(throws_markup(row), {"jm-sheet-mono"}, true), column++, line);
    if (pass) cell(label(words_text(row), {"jm-sheet-text"}), column, line);
  }
  return grid;
}

GtkWidget* legend_grid(const Sheet& sheet) {
  GtkWidget* grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
  gtk_grid_set_row_spacing(GTK_GRID(grid), 1);
  int row = 0;
  for (const auto& [term, meaning] : legend(sheet)) {
    const bool mark = term == "X" || term == "||";
    gtk_grid_attach(GTK_GRID(grid), label(term, {mark ? "jm-sheet-mono" : "jm-sheet-text", "dim-label"}), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), wrapping(label(meaning, {"jm-sheet-text", "dim-label"})), 1, row, 1, 1);
    row++;
  }
  return grid;
}

struct DiagramData {
  std::shared_ptr<const Source> source;
};

GtkWidget* diagram_area(const std::shared_ptr<const Source>& source) {
  GtkWidget* area = gtk_drawing_area_new();
  gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(area), static_cast<int>(std::ceil(diagram_min_width(*source))));
  gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(area), static_cast<int>(diagram_height(*source)));
  gtk_widget_set_hexpand(area, TRUE);
  gtk_drawing_area_set_draw_func(
      GTK_DRAWING_AREA(area),
      +[](GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer data) {
        const Source& source = *static_cast<DiagramData*>(data)->source;
        GdkRGBA fg;
        gtk_widget_get_color(GTK_WIDGET(area), &fg);
        const Rgba ink{fg.red, fg.green, fg.blue, fg.alpha};
        const Rgba secondary = ink.with_alpha(0.55);
        DiagramColors colors{ink, secondary.with_alpha(0.5), secondary, rgb(0x0284c7), {}};
        for (int j = 0; j < source.sheet.jugglers; ++j) colors.jugglers.push_back(juggler_color(source, j).value_or(ink));
        draw_diagram(cr, source, width, height, colors);
      },
      new DiagramData{source}, [](gpointer data) { delete static_cast<DiagramData*>(data); });
  gtk_accessible_update_property(GTK_ACCESSIBLE(area), GTK_ACCESSIBLE_PROPERTY_LABEL, str::diagram(), -1);
  return area;
}

// The sheet's contents on screen (PatternSheetContent)
GtkWidget* content(const std::shared_ptr<const Source>& source) {
  const Sheet& sheet = source->sheet;
  GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);

  GtkWidget* heading = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
  gtk_box_append(GTK_BOX(heading), wrapping(label(source->name, {"jm-sheet-name"})));
  if (source->site != source->name) {
    GtkWidget* site = wrapping(label(source->site, {"jm-sheet-site"}), PANGO_WRAP_CHAR);
    gtk_label_set_selectable(GTK_LABEL(site), TRUE);
    gtk_box_append(GTK_BOX(heading), site);
  }
  gtk_box_append(GTK_BOX(heading), wrapping(label(facts(sheet), {"jm-sheet-mono", "dim-label"})));
  gtk_box_append(GTK_BOX(heading), wrapping(label(start_text(sheet), {"jm-sheet-mono"})));
  gtk_box_append(GTK_BOX(box), heading);

  gtk_box_append(GTK_BOX(box), sideways(table_grid(*source)));
  if (!legend(sheet).empty()) gtk_box_append(GTK_BOX(box), legend_grid(sheet));
  gtk_box_append(GTK_BOX(box), sideways(diagram_area(source)));
  return box;
}

struct QrData {
  qrcodegen::QrCode qr;
};

// The link's QR code, at least a pixel a module; none for a link too long for one
GtkWidget* qr_area(const std::string& url) {
  auto qr = qr_code(url);
  if (!qr) return nullptr;
  const int size = std::max(kQrSize, qr->getSize() + 2 * kQrPadding);
  GtkWidget* area = gtk_drawing_area_new();
  gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(area), size);
  gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(area), size);
  gtk_widget_set_valign(area, GTK_ALIGN_START);
  gtk_drawing_area_set_draw_func(
      GTK_DRAWING_AREA(area),
      +[](GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer data) {
        const qrcodegen::QrCode& qr = static_cast<QrData*>(data)->qr;
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_paint(cr);
        // whole device pixels per module, so the code stays sharp
        const double scale = gtk_widget_get_scale_factor(GTK_WIDGET(area));
        const double size = (std::min(width, height) - 2 * kQrPadding) * scale;
        const double drawn = std::max(1.0, std::floor(size / qr.getSize())) * qr.getSize() / scale;
        draw_qr(cr, qr, std::round((width - drawn) / 2 * scale) / scale, std::round((height - drawn) / 2 * scale) / scale,
                drawn);
      },
      new QrData{std::move(*qr)}, [](gpointer data) { delete static_cast<QrData*>(data); });
  gtk_accessible_update_property(GTK_ACCESSIBLE(area), GTK_ACCESSIBLE_PROPERTY_LABEL, str::scanHint(), -1);
  return area;
}

GtkWidget* labeled_button(const char* icon, const char* text) {
  GtkWidget* button = gtk_button_new();
  GtkWidget* content = adw_button_content_new();
  adw_button_content_set_icon_name(ADW_BUTTON_CONTENT(content), icon);
  adw_button_content_set_label(ADW_BUTTON_CONTENT(content), text);
  gtk_button_set_child(GTK_BUTTON(button), content);
  return button;
}
}  // namespace

bool show_pattern_sheet(GtkWidget* parent, const Model& model) {
  auto read = read_source(model);
  if (!read) return false;
  const auto source = std::make_shared<const Source>(std::move(*read));

  GtkWidget* sheet = content(source);
  gtk_widget_set_margin_start(sheet, 18);
  gtk_widget_set_margin_end(sheet, 18);
  gtk_widget_set_margin_bottom(sheet, 12);
  GtkWidget* scrolled = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), sheet);
  gtk_widget_set_vexpand(scrolled, TRUE);

  // Below the sheet: the QR code beside the link, then Copy link and Print
  GtkWidget* link = wrapping(label(source->url, {"jm-sheet-link", "dim-label"}), PANGO_WRAP_CHAR);
  gtk_label_set_selectable(GTK_LABEL(link), TRUE);
  gtk_widget_set_hexpand(link, TRUE);
  gtk_widget_set_valign(link, GTK_ALIGN_START);
  GtkWidget* share = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  int footer_height = kFooterHeight;
  if (GtkWidget* qr = qr_area(source->url)) {
    gtk_box_append(GTK_BOX(share), qr);
    footer_height = std::max(footer_height, gtk_drawing_area_get_content_height(GTK_DRAWING_AREA(qr)));
  }
  gtk_box_append(GTK_BOX(share), link);
  // a long link scrolls, so the buttons stay in reach
  GtkWidget* share_scrolled = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(share_scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(share_scrolled), TRUE);
  gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(share_scrolled), footer_height);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(share_scrolled), share);

  GtkWidget* copy = labeled_button("edit-copy-symbolic", str::copyLink());
  GtkWidget* print = labeled_button("printer-symbolic", str::print());
  gtk_widget_add_css_class(print, "suggested-action");
  GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_halign(buttons, GTK_ALIGN_END);
  gtk_box_append(GTK_BOX(buttons), copy);
  gtk_box_append(GTK_BOX(buttons), print);

  GtkWidget* footer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_widget_set_margin_start(footer, 18);
  gtk_widget_set_margin_end(footer, 18);
  gtk_widget_set_margin_top(footer, 12);
  gtk_widget_set_margin_bottom(footer, 18);
  gtk_box_append(GTK_BOX(footer), share_scrolled);
  gtk_box_append(GTK_BOX(footer), buttons);

  GtkWidget* body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_box_append(GTK_BOX(body), scrolled);
  gtk_box_append(GTK_BOX(body), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
  gtk_box_append(GTK_BOX(body), footer);
  GtkWidget* toasts = adw_toast_overlay_new();
  adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(toasts), body);

  GtkWidget* header = adw_header_bar_new();
  adw_header_bar_set_show_title(ADW_HEADER_BAR(header), FALSE);
  GtkWidget* view = adw_toolbar_view_new();
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view), header);
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), toasts);

  AdwDialog* dialog = adw_dialog_new();
  adw_dialog_set_title(dialog, str::sheetTitle());
  adw_dialog_set_content_width(dialog, kDialogWidth);
  adw_dialog_set_content_height(dialog, kDialogHeight);
  adw_dialog_set_child(dialog, view);

  g_object_set_data_full(G_OBJECT(copy), "url", g_strdup(source->url.c_str()), g_free);
  g_signal_connect(copy, "clicked", G_CALLBACK(+[](GtkButton* button, gpointer toasts) {
                     const char* url = static_cast<const char*>(g_object_get_data(G_OBJECT(button), "url"));
                     gdk_clipboard_set_text(gtk_widget_get_clipboard(GTK_WIDGET(button)), url);
                     AdwToast* toast = adw_toast_new(str::copied());
                     adw_toast_set_timeout(toast, 2);
                     adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(toasts), toast);
                   }),
                   toasts);
  g_object_set_data_full(G_OBJECT(print), "source", new std::shared_ptr<const Source>(source),
                         [](gpointer data) { delete static_cast<std::shared_ptr<const Source>*>(data); });
  g_signal_connect(print, "clicked", G_CALLBACK(+[](GtkButton* button, gpointer) {
                     const auto& source =
                         *static_cast<std::shared_ptr<const Source>*>(g_object_get_data(G_OBJECT(button), "source"));
                     print_sheet(GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(button))), source);
                   }),
                   nullptr);

  adw_dialog_set_focus(dialog, copy);
  adw_dialog_present(dialog, parent);
  return true;
}
