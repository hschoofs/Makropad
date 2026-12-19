#include "menu.h"

#include <Arduino.h>

#include "font_de.h"
#include "icons.h"
#include "settings.h"

namespace {

// ---------- Schriften (an einer Stelle, damit sie sich spaeter austauschen lassen) ----------
const lv_font_t *const FONT_SMALL = &font_de_14;
const lv_font_t *const FONT_MEDIUM = &font_de_20;
const lv_font_t *const FONT_LARGE = &font_de_28;

// ---------- Farben ----------
const lv_color_t COLOR_BG = lv_color_black();
const lv_color_t COLOR_TEXT = lv_color_hex(0xEDEDED);
const lv_color_t COLOR_HINT = lv_color_hex(0x8A8A8A);
const lv_color_t COLOR_FAINT = lv_color_hex(0x555555);
const lv_color_t COLOR_TRACK = lv_color_hex(0x262626);
const lv_color_t COLOR_BUTTON = lv_color_hex(0x262626);
const lv_color_t COLOR_ON = lv_color_hex(0x2EBD59);

// ---------- Ring ----------
constexpr int RING_BUTTON_SIZE = 50;
constexpr int RING_RADIUS = 84;  // Abstand der Tastenmitten vom Bildschirmmittelpunkt
constexpr int MAX_RING = 8;      // Gruppen + Schliessen

// ---------- Wert-Seite ----------
constexpr int GAUGE_SIZE = 232;
constexpr int GAUGE_ROTATION = 135;  // 270 Grad, unten offen
constexpr int GAUGE_SWEEP = 270;

// ---------- Liste ----------
constexpr int LIST_ARC_ROTATION = 330;  // Positionsanzeige rechts: 60 Grad um "3 Uhr"
constexpr int LIST_ARC_SWEEP = 60;

enum class View : uint8_t { Ring, List, Edit };

View view = View::Ring;
Mode currentMode = Mode::Volume;
int ringSel = 0;  // 0..groupCount()-1 = Gruppe, groupCount() = Schliessen
int listSel = 0;  // 0..groupSize()-1 = Eintrag, groupSize() = Zurueck
int editItem = -1;  // Eintrag auf der Wert-Seite (bleibt fest, auch wenn sich die Liste aendert)

lv_obj_t *page;
// Ring
lv_obj_t *ringLayer;
lv_obj_t *ringButtons[MAX_RING];
lv_obj_t *ringIcons[MAX_RING];
lv_obj_t *ringSymbols[MAX_RING];
lv_point_t ringPos[MAX_RING];
lv_obj_t *ringName;
// Liste
lv_obj_t *listLayer;
lv_obj_t *listTitle;
lv_obj_t *listTitleIcon;
lv_obj_t *listNameIcon;
lv_obj_t *listAbove[2];  // [0] = direkt darueber, [1] = zwei darueber
lv_obj_t *listBelow[2];
lv_obj_t *listName;
lv_obj_t *listValue;
lv_obj_t *listHint;
lv_obj_t *listArc;
// Wert
lv_obj_t *editLayer;
lv_obj_t *editTitle;
lv_obj_t *editSymbol;
lv_obj_t *editIcon;
lv_obj_t *editName;
lv_obj_t *editValue;
lv_obj_t *editDetail;
lv_obj_t *editHint;
lv_obj_t *editTrack;
lv_obj_t *editGauge;

int ringCount() {
  return settings::groupCount() + 1;
}

bool isCloseEntry(int i) {
  return i == settings::groupCount();
}

int listCount() {
  return settings::groupSize(ringSel) + 1;
}

bool isBackEntry(int i) {
  return i == settings::groupSize(ringSel);
}

int currentItem() {
  return settings::groupItem(ringSel, listSel);
}

lv_obj_t *createLayer(lv_obj_t *parent) {
  lv_obj_t *layer = lv_obj_create(parent);
  lv_obj_remove_style_all(layer);
  lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
  lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return layer;
}

lv_obj_t *createText(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, int y, int width = 0) {
  lv_obj_t *label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, color, 0);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  if (width > 0) {
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(label, width);
  }
  lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
  return label;
}

lv_obj_t *createArc(lv_obj_t *parent, int size, int width, lv_color_t color) {
  lv_obj_t *arc = lv_arc_create(parent);
  lv_obj_set_size(arc, size, size);
  lv_obj_center(arc);
  lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
  lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
  lv_arc_set_bg_angles(arc, 0, 360);
  return arc;
}

void setHidden(lv_obj_t *obj, bool hidden) {
  if (hidden) {
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

// Pixel-Art-Symbol, kantenscharf vergroessert (zoom: 1 = 20 px, 2 = 40 px)
lv_obj_t *createIcon(lv_obj_t *parent, int zoom) {
  lv_obj_t *img = lv_img_create(parent);
  lv_img_set_antialias(img, false);
  lv_img_set_size_mode(img, LV_IMG_SIZE_MODE_REAL);  // Objekt so gross wie das vergroesserte Bild
  lv_img_set_zoom(img, LV_IMG_ZOOM_NONE * zoom);
  return img;
}

// Bild zeigen, wenn es das Symbol gibt, sonst das LVGL-Zeichen im Ersatz-Label
void setIcon(lv_obj_t *img, lv_obj_t *fallback, const char *iconName, const char *symbol) {
  const lv_img_dsc_t *dsc = icons::find(iconName);
  if (dsc) lv_img_set_src(img, dsc);
  setHidden(img, dsc == nullptr);
  if (fallback) {
    lv_label_set_text(fallback, symbol);
    setHidden(fallback, dsc != nullptr);
  }
}

// Zeile aus Symbol (1-fach) und Text, gemeinsam mittig ausgerichtet
lv_obj_t *createIconRow(lv_obj_t *parent, int y, lv_obj_t *&icon, lv_obj_t *&label, const lv_font_t *font,
                        lv_color_t color) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, 6, 0);
  lv_obj_align(row, LV_ALIGN_CENTER, 0, y);
  icon = createIcon(row, 1);
  label = lv_label_create(row);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, color, 0);
  return row;
}

// Farbe eines Werts: eigene Farbe (LED-Farbe), gruen beim Bearbeiten bzw. fuer "an", grau fuer "aus"
lv_color_t valueColor(int item, bool editing) {
  const int32_t own = settings::valueColor(item, currentMode);
  if (own >= 0) return lv_color_hex(own);
  if (editing) return COLOR_ON;
  if (settings::isReadOnly(item)) return COLOR_TEXT;
  if (!settings::isOn(item)) return COLOR_HINT;
  return settings::isToggle(item) ? COLOR_ON : COLOR_TEXT;
}

String entryName(int i) {
  if (isBackEntry(i)) return LV_SYMBOL_LEFT " Zurück";
  return settings::name(settings::groupItem(ringSel, i));
}

// ---------- Aufbau ----------
void buildRing() {
  ringLayer = createLayer(page);
  const int n = min(ringCount(), MAX_RING);
  for (int i = 0; i < n; ++i) {
    // gleichmaessig im Kreis, beginnend oben, im Uhrzeigersinn (wie die Makro-Seite)
    const float angle = -PI / 2 + 2 * PI * i / n;
    lv_obj_t *btn = lv_obj_create(ringLayer);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, RING_BUTTON_SIZE, RING_BUTTON_SIZE);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(btn, COLOR_BUTTON, 0);
    lv_obj_set_style_border_color(btn, COLOR_TEXT, 0);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    ringPos[i].x = lroundf(RING_RADIUS * cosf(angle));
    ringPos[i].y = lroundf(RING_RADIUS * sinf(angle));
    lv_obj_align(btn, LV_ALIGN_CENTER, ringPos[i].x, ringPos[i].y);

    lv_obj_t *sym = lv_label_create(btn);
    lv_obj_set_style_text_font(sym, FONT_MEDIUM, 0);
    lv_obj_set_style_text_color(sym, COLOR_TEXT, 0);
    lv_obj_center(sym);
    lv_obj_t *img = createIcon(btn, 2);
    lv_obj_center(img);
    if (isCloseEntry(i)) {
      setIcon(img, sym, "close", LV_SYMBOL_CLOSE);
    } else {
      setIcon(img, sym, settings::groupIcon(i), settings::groupSymbol(i));
    }
    ringButtons[i] = btn;
    ringIcons[i] = img;
    ringSymbols[i] = sym;
  }
  ringName = createText(ringLayer, FONT_MEDIUM, COLOR_TEXT, 0, 116);
}

void buildList() {
  listLayer = createLayer(page);
  createIconRow(listLayer, -94, listTitleIcon, listTitle, FONT_SMALL, COLOR_HINT);
  listAbove[1] = createText(listLayer, FONT_SMALL, COLOR_FAINT, -70);
  listAbove[0] = createText(listLayer, FONT_SMALL, COLOR_HINT, -48);
  createIconRow(listLayer, -20, listNameIcon, listName, FONT_MEDIUM, COLOR_TEXT);
  listValue = createText(listLayer, FONT_MEDIUM, COLOR_TEXT, 6);
  // Zusatzzeile direkt unter dem Wert (dort ist der Kreis breit genug), einzeilig
  listHint = createText(listLayer, FONT_SMALL, COLOR_HINT, 28, 190);
  lv_label_set_long_mode(listHint, LV_LABEL_LONG_DOT);
  listBelow[0] = createText(listLayer, FONT_SMALL, COLOR_HINT, 54);
  listBelow[1] = createText(listLayer, FONT_SMALL, COLOR_FAINT, 76);

  lv_obj_t *track = createArc(listLayer, GAUGE_SIZE, 4, COLOR_TRACK);
  lv_arc_set_rotation(track, LIST_ARC_ROTATION);
  lv_arc_set_angles(track, 0, LIST_ARC_SWEEP);
  listArc = createArc(listLayer, GAUGE_SIZE, 8, COLOR_HINT);
  lv_arc_set_rotation(listArc, LIST_ARC_ROTATION);
}

void buildEdit() {
  editLayer = createLayer(page);
  editTrack = createArc(editLayer, GAUGE_SIZE, 6, COLOR_TRACK);
  lv_arc_set_rotation(editTrack, GAUGE_ROTATION);
  lv_arc_set_angles(editTrack, 0, GAUGE_SWEEP);
  editGauge = createArc(editLayer, GAUGE_SIZE, 10, COLOR_ON);
  lv_arc_set_rotation(editGauge, GAUGE_ROTATION);

  editTitle = createText(editLayer, FONT_SMALL, COLOR_HINT, -84);
  editSymbol = createText(editLayer, FONT_MEDIUM, COLOR_TEXT, -56);
  editIcon = createIcon(editLayer, 2);
  lv_obj_align(editIcon, LV_ALIGN_CENTER, 0, -58);
  editName = createText(editLayer, FONT_MEDIUM, COLOR_TEXT, -30);
  editValue = createText(editLayer, FONT_LARGE, COLOR_TEXT, 6);
  editDetail = createText(editLayer, FONT_SMALL, COLOR_HINT, 38, 160);
  editHint = createText(editLayer, FONT_SMALL, COLOR_HINT, 88);
}

// ---------- Anzeige ----------
void refreshRing() {
  for (int i = 0; i < min(ringCount(), MAX_RING); ++i) {
    const bool sel = i == ringSel;
    lv_obj_set_style_border_width(ringButtons[i], sel ? 3 : 0, 0);
    lv_obj_set_style_bg_color(ringButtons[i], sel ? lv_color_hex(0x3A3A3A) : COLOR_BUTTON, 0);
  }
  lv_label_set_text(ringName, isCloseEntry(ringSel) ? "Schließen" : settings::groupName(ringSel));
}

void setListRow(lv_obj_t *label, int index) {
  const bool valid = index >= 0 && index < listCount();
  setHidden(label, !valid);
  if (valid) lv_label_set_text(label, entryName(index).c_str());
}

void refreshList() {
  // Eintraege koennen erscheinen/verschwinden (z. B. Hintergrund nur bei Katze)
  listSel = constrain(listSel, 0, listCount() - 1);
  lv_label_set_text(listTitle, settings::groupName(ringSel));
  setIcon(listTitleIcon, nullptr, settings::groupIcon(ringSel), "");
  setListRow(listAbove[0], listSel - 1);
  setListRow(listAbove[1], listSel - 2);
  setListRow(listBelow[0], listSel + 1);
  setListRow(listBelow[1], listSel + 2);
  if (isBackEntry(listSel)) {
    lv_label_set_text(listName, "Zurück");
    setIcon(listNameIcon, nullptr, "back", "");
  } else {
    lv_label_set_text(listName, entryName(listSel).c_str());
    setIcon(listNameIcon, nullptr, settings::icon(currentItem()), "");
  }

  if (isBackEntry(listSel)) {
    setHidden(listValue, true);
    setHidden(listHint, true);
  } else {
    const int item = currentItem();
    setHidden(listValue, false);
    lv_label_set_text(listValue, settings::valueText(item).c_str());
    lv_obj_set_style_text_color(listValue, valueColor(item, false), 0);
    // Schalter und Anzeigen haben keine eigene Seite: ihre Zusatzzeile steht hier, ebenso der Modus
    // bei der Knopf-Belegung. Andere Werte zeigen sie auf der Wert-Seite (weniger Text in der Liste).
    const String detail = settings::detailText(item);
    const bool showDetail = settings::detailInList(item) && detail.length();
    setHidden(listHint, !showDetail);
    if (showDetail) lv_label_set_text(listHint, detail.c_str());
  }

  // Position: Abschnitt auf dem Bogen rechts
  const int n = listCount();
  lv_arc_set_angles(listArc, listSel * LIST_ARC_SWEEP / n, (listSel + 1) * LIST_ARC_SWEEP / n);
}

void refreshEdit() {
  const int item = editItem;
  lv_label_set_text(editTitle, settings::groupName(ringSel));
  setIcon(editIcon, editSymbol, settings::icon(item), settings::symbol(item));
  lv_label_set_text(editName, settings::name(item));
  lv_label_set_text(editValue, settings::valueText(item).c_str());
  const lv_color_t color = valueColor(item, true);
  lv_obj_set_style_text_color(editValue, color, 0);

  const String detail = settings::detailText(item);
  lv_label_set_text(editDetail, detail.c_str());
  setHidden(editDetail, detail.length() == 0);

  const int percent = settings::valuePercent(item);
  setHidden(editTrack, percent < 0);
  setHidden(editGauge, percent < 0);
  if (percent >= 0) {
    lv_arc_set_angles(editGauge, 0, percent * GAUGE_SWEEP / 100);
    lv_obj_set_style_arc_color(editGauge, color, LV_PART_INDICATOR);
  }
  lv_label_set_text(editHint, "Drehen, Klick: OK");
}

void showView(View v) {
  view = v;
  setHidden(ringLayer, v != View::Ring);
  setHidden(listLayer, v != View::List);
  setHidden(editLayer, v != View::Edit);
  menu::refresh();
}

void finishEdit() {
  settings::save();
  showView(View::List);
}

}  // namespace

namespace menu {

void build(lv_obj_t *screen) {
  page = createLayer(screen);
  lv_obj_set_style_bg_color(page, COLOR_BG, 0);
  lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
  buildRing();
  buildList();
  buildEdit();
  lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);
}

void show(Mode current) {
  currentMode = current;
  settings::setMenuMode(current);
  showView(View::Ring);
  lv_obj_clear_flag(page, LV_OBJ_FLAG_HIDDEN);
}

void hide() {
  settings::save();
  view = View::Ring;
  lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);
}

void refresh() {
  switch (view) {
    case View::Ring: refreshRing(); break;
    case View::List: refreshList(); break;
    case View::Edit: refreshEdit(); break;
  }
}

void rotate(int delta, int accel) {
  switch (view) {
    case View::Ring: {
      const int n = ringCount();
      ringSel = ((ringSel + delta) % n + n) % n;
      break;
    }
    case View::List:
      listSel = constrain(listSel + delta, 0, listCount() - 1);
      break;
    case View::Edit:
      settings::adjust(editItem, settings::isContinuous(editItem) ? delta * accel : delta);
      break;
  }
  refresh();
}

Result click() {
  switch (view) {
    case View::Ring:
      if (isCloseEntry(ringSel)) return Result::Close;
      listSel = 0;
      showView(View::List);
      break;
    case View::List: {
      if (isBackEntry(listSel)) {
        showView(View::Ring);
        break;
      }
      const int item = currentItem();
      if (settings::isReadOnly(item)) break;
      if (settings::isToggle(item)) {
        settings::toggle(item);
        refresh();
      } else {
        editItem = item;
        showView(View::Edit);
      }
      break;
    }
    case View::Edit:
      finishEdit();
      break;
  }
  return Result::None;
}

Result back() {
  switch (view) {
    case View::Ring: return Result::Close;
    case View::List: showView(View::Ring); break;
    case View::Edit: finishEdit(); break;
  }
  return Result::None;
}

Result tap(int x, int y) {
  if (view == View::Ring) {
    const int r = RING_BUTTON_SIZE / 2 + 6;  // etwas Toleranz um die Taste
    for (int i = 0; i < min(ringCount(), MAX_RING); ++i) {
      const int dx = x - (LV_HOR_RES / 2 + ringPos[i].x);
      const int dy = y - (LV_VER_RES / 2 + ringPos[i].y);
      if (dx * dx + dy * dy <= r * r) {
        ringSel = i;
        return click();
      }
    }
    // Tippen in die Mitte oeffnet die gewaehlte Gruppe
    const int dx = x - LV_HOR_RES / 2;
    const int dy = y - LV_VER_RES / 2;
    if (dx * dx + dy * dy <= 55 * 55) return click();
    return Result::None;
  }
  return click();
}

}  // namespace menu
