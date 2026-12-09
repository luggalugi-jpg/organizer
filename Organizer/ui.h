#pragma once
// Oberfläche des Organizers: Zeichnen der Seiten und Auswerten von Taps.
// Plattformunabhängig (nur LovyanGFX + model.h).

#include <stdio.h>
#include <stdlib.h>
#include "model.h"
#include "config.h"
#include "fonts_de.h"

// ---------- Layout ----------
static const int UI_W     = 480;
static const int UI_H     = 320;
static const int TOP_H    = 44;
static const int TAB_Y    = 272;
static const int TAB_H    = UI_H - TAB_Y;
static const int CONT_Y   = TOP_H;
static const int CONT_H   = TAB_Y - TOP_H;
static const int TASK_ROW = 52;

// ---------- Farben (RGB888) ----------
static const uint32_t COL_BG     = 0x0B0F14u;
static const uint32_t COL_PANEL  = 0x141B23u;
static const uint32_t COL_PANEL2 = 0x1E2731u;
static const uint32_t COL_LINE   = 0x26313Du;
static const uint32_t COL_TEXT   = 0xE8EEF2u;
static const uint32_t COL_DIM    = 0x8696A6u;
static const uint32_t COL_ACCENT = 0x2EC4FFu;
static const uint32_t COL_WARN   = 0xFFB020u;
static const uint32_t COL_RED    = 0xFF5A5Au;
static const uint32_t COL_GREEN  = 0x4CD97Bu;

static const char* WD_LONG[]  = {"Sonntag","Montag","Dienstag","Mittwoch","Donnerstag","Freitag","Samstag"};
static const char* WD_SHORT[] = {"So","Mo","Di","Mi","Do","Fr","Sa"};
static const char* MON_LONG[] = {"Januar","Februar","März","April","Mai","Juni","Juli",
                                 "August","September","Oktober","November","Dezember"};

#define F_SMALL  (&orgfont16)
#define F_TEXT   (&orgfont24)
#define F_BOLD   (&orgfont24b)
#define F_CLOCK  (&fonts::DejaVu72)
#define F_BIGNUM (&fonts::DejaVu40)

using lgfx::textdatum_t;

// ---------- Hilfsfunktionen ----------

static time_t dayStart(time_t t) {
  struct tm tmv; localtime_r(&t, &tmv);
  tmv.tm_hour = 0; tmv.tm_min = 0; tmv.tm_sec = 0; tmv.tm_isdst = -1;
  return mktime(&tmv);
}

static time_t addDays(time_t day0, int n) {
  struct tm tmv; localtime_r(&day0, &tmv);
  tmv.tm_mday += n; tmv.tm_hour = 0; tmv.tm_min = 0; tmv.tm_sec = 0; tmv.tm_isdst = -1;
  return mktime(&tmv);
}

static void fmtHM(time_t t, char* out, size_t n) {
  struct tm tmv; localtime_r(&t, &tmv);
  snprintf(out, n, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
}

// Text auf maxW Pixel kürzen (UTF-8-sicher), mit ".." am Ende
static void fitText(LovyanGFX* g, const char* in, int maxW, char* out, size_t outSize) {
  strncpy(out, in, outSize - 1); out[outSize - 1] = 0;
  if (g->textWidth(out) <= maxW) return;
  size_t len = strlen(out);
  char tmp[160];
  while (len > 0) {
    do { len--; } while (len > 0 && (((uint8_t)out[len]) & 0xC0) == 0x80);
    out[len] = 0;
    while (len > 0 && out[len - 1] == ' ') out[--len] = 0;
    snprintf(tmp, sizeof(tmp), "%s..", out);
    if (g->textWidth(tmp) <= maxW) { strncpy(out, tmp, outSize - 1); out[outSize - 1] = 0; return; }
  }
  strncpy(out, "..", outSize);
}

static void drawFit(LovyanGFX* g, const char* s, int x, int y, int maxW) {
  char buf[160];
  fitText(g, s, maxW, buf, sizeof(buf));
  g->drawString(buf, x, y);
}

static void fmtTemp(float t, char* out, size_t n) {
  snprintf(out, n, "%.1f", t);
  for (char* p = out; *p; p++) if (*p == '.') *p = ',';
}

static int openTaskCount(const AppData& d) {
  int n = 0;
  for (int i = 0; i < d.taskCount; i++) if (!d.tasks[i].doneLocal) n++;
  return n;
}

// Datum "YYYY-MM-DD" -> time_t (lokale Mitternacht)
static time_t parseDate(const char* s) {
  struct tm tmv = {};
  if (sscanf(s, "%d-%d-%d", &tmv.tm_year, &tmv.tm_mon, &tmv.tm_mday) != 3) return 0;
  tmv.tm_year -= 1900; tmv.tm_mon -= 1; tmv.tm_isdst = -1;
  return mktime(&tmv);
}

// Fälligkeits-Text und Farbe einer Aufgabe
static void taskDueLabel(const TaskItem& t, time_t now, char* out, size_t n, uint32_t& col) {
  col = COL_DIM; out[0] = 0;
  if (!t.due[0]) return;
  time_t due = parseDate(t.due);
  if (!due) return;
  time_t today = dayStart(now);
  if (due < today)                  { snprintf(out, n, "überfällig"); col = COL_RED; }
  else if (due == today)            { snprintf(out, n, "heute");      col = COL_WARN; }
  else if (due == addDays(today,1)) { snprintf(out, n, "morgen"); }
  else {
    struct tm tmv; localtime_r(&due, &tmv);
    snprintf(out, n, "%s %d.%d.", WD_SHORT[tmv.tm_wday], tmv.tm_mday, tmv.tm_mon + 1);
  }
}

static int dueTodayCount(const AppData& d, time_t now) {
  int n = 0; time_t today = dayStart(now);
  for (int i = 0; i < d.taskCount; i++) {
    const TaskItem& t = d.tasks[i];
    if (t.doneLocal || !t.due[0]) continue;
    time_t due = parseDate(t.due);
    if (due && due <= today) n++;
  }
  return n;
}

static int eventsOnDay(const AppData& d, time_t ds, time_t de) {
  int n = 0;
  for (int i = 0; i < d.eventCount; i++)
    if (d.events[i].start < de && d.events[i].end > ds) n++;
  return n;
}

// Zeitspalte eines Termins bezogen auf einen Tag
static void eventTimeOnDay(const CalEvent& e, time_t ds, time_t de, char* out, size_t n) {
  char a[8], b[8];
  if (e.allDay || (e.start <= ds && e.end >= de)) { snprintf(out, n, "ganztägig"); return; }
  fmtHM(e.start, a, sizeof(a)); fmtHM(e.end, b, sizeof(b));
  if (e.start < ds)      snprintf(out, n, "bis %s", b);
  else if (e.end > de)   snprintf(out, n, "ab %s", a);
  else                   snprintf(out, n, "%s-%s", a, b);
}

// ---------- Bausteine ----------

static void drawCheckbox(LovyanGFX* g, int x, int y, bool checked) {
  if (checked) {
    g->fillRoundRect(x, y, 28, 28, 6, COL_ACCENT);
    for (int k = -1; k <= 1; k++) {
      g->drawLine(x + 6, y + 14 + k, x + 12, y + 20 + k, COL_BG);
      g->drawLine(x + 12, y + 20 + k, x + 22, y + 8 + k, COL_BG);
    }
  } else {
    g->drawRoundRect(x, y, 28, 28, 6, COL_DIM);
    g->drawRoundRect(x + 1, y + 1, 26, 26, 5, COL_DIM);
  }
}

static void drawScrollbar(LovyanGFX* g, int scroll, int contentH) {
  if (contentH <= CONT_H) return;
  int barH = CONT_H * CONT_H / contentH; if (barH < 24) barH = 24;
  int y = CONT_Y + (CONT_H - barH) * scroll / (contentH - CONT_H);
  g->fillRoundRect(UI_W - 5, y, 3, barH, 1, COL_LINE);
}

static void drawTopBar(LovyanGFX* g, const AppData& d, const UiState& ui, time_t now) {
  g->fillRect(0, 0, UI_W, TOP_H, COL_PANEL);
  struct tm tmv; localtime_r(&now, &tmv);
  char buf[64];
  g->setTextDatum(textdatum_t::middle_left);
  g->setFont(F_TEXT);
  g->setTextColor(COL_TEXT);
  if (ui.page == PAGE_TODAY)
    snprintf(buf, sizeof(buf), "%s, %d. %s", WD_LONG[tmv.tm_wday], tmv.tm_mday, MON_LONG[tmv.tm_mon]);
  else
    snprintf(buf, sizeof(buf), "%02d:%02d · %s, %d. %s", tmv.tm_hour, tmv.tm_min,
             WD_SHORT[tmv.tm_wday], tmv.tm_mday, MON_LONG[tmv.tm_mon]);
  drawFit(g, buf, 14, TOP_H / 2, 290);

  // Raumklima rechts
  if (d.haveSensor && !isnan(d.temp)) {
    char t[12]; fmtTemp(d.temp, t, sizeof(t));
    snprintf(buf, sizeof(buf), "%s°C  %d%%", t, (int)lroundf(d.hum));
    g->setTextDatum(textdatum_t::middle_right);
    g->setTextColor(d.hum >= HUMIDITY_WARN ? COL_WARN : COL_TEXT);
    g->drawString(buf, UI_W - 30, TOP_H / 2);
  }

  // Status-Punkt: grün = aktuell, orange = lädt, rot = Fehler, grau = kein WLAN
  uint32_t c = COL_GREEN;
  if (!d.wifiOk) c = COL_DIM;
  else if (d.syncing) c = COL_WARN;
  else if (d.syncError || !d.haveData) c = COL_RED;
  g->fillCircle(UI_W - 14, TOP_H / 2, 5, c);
}

static void drawTabs(LovyanGFX* g, const AppData& d, const UiState& ui) {
  g->fillRect(0, TAB_Y, UI_W, TAB_H, COL_PANEL);
  const char* names[PAGE_COUNT] = {"Heute", "To-dos", "Woche", "Musik"};
  const int tw = UI_W / PAGE_COUNT;
  int open = openTaskCount(d);
  g->setFont(F_TEXT);
  g->setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < PAGE_COUNT; i++) {
    int x0 = i * tw;
    bool act = (ui.page == i);
    if (act) g->fillRect(x0 + 14, TAB_Y, tw - 28, 3, COL_ACCENT);
    g->setTextColor(act ? COL_ACCENT : COL_DIM);
    char buf[24];
    if (i == PAGE_TASKS && open > 0) snprintf(buf, sizeof(buf), "%s %d", names[i], open);
    else snprintf(buf, sizeof(buf), "%s", names[i]);
    g->drawString(buf, x0 + tw / 2, TAB_Y + TAB_H / 2 + 1);
    if (i == PAGE_MUSIC && d.music.playing && !act)        // kleiner Punkt: Musik läuft
      g->fillCircle(x0 + tw / 2 + g->textWidth(buf) / 2 + 9, TAB_Y + TAB_H / 2 + 1, 3, COL_GREEN);
  }
}

static void drawCentered(LovyanGFX* g, const char* l1, const char* l2) {
  g->setTextDatum(textdatum_t::middle_center);
  g->setFont(F_TEXT); g->setTextColor(COL_TEXT);
  g->drawString(l1, UI_W / 2, CONT_Y + CONT_H / 2 - (l2 ? 14 : 0));
  if (l2) {
    g->setFont(F_SMALL); g->setTextColor(COL_DIM);
    g->drawString(l2, UI_W / 2, CONT_Y + CONT_H / 2 + 18);
  }
}

// ---------- Seite: Heute ----------

static void drawToday(LovyanGFX* g, const AppData& d, time_t now) {
  struct tm tmv; localtime_r(&now, &tmv);
  char buf[96];

  // Uhr
  g->setFont(F_CLOCK);
  g->setTextDatum(textdatum_t::top_left);
  g->setTextColor(COL_TEXT);
  snprintf(buf, sizeof(buf), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
  g->drawString(buf, 12, CONT_Y + 10);

  // Zusammenfassung unter der Uhr
  time_t ds = dayStart(now), de = addDays(ds, 1);
  int evToday = 0;
  for (int i = 0; i < d.eventCount; i++)
    if (d.events[i].start < de && d.events[i].end > now) evToday++;
  int due = dueTodayCount(d, now);
  int open = openTaskCount(d);
  if (evToday == 0)      snprintf(buf, sizeof(buf), "Heute keine Termine mehr");
  else if (evToday == 1) snprintf(buf, sizeof(buf), "Heute noch 1 Termin");
  else                   snprintf(buf, sizeof(buf), "Heute noch %d Termine", evToday);
  char b2[48];
  if (due > 0)       snprintf(b2, sizeof(b2), " · %d fällig", due);
  else if (open > 0) snprintf(b2, sizeof(b2), " · %d offen", open);
  else               b2[0] = 0;
  strncat(buf, b2, sizeof(buf) - strlen(buf) - 1);
  g->setFont(F_SMALL);
  g->setTextColor(due > 0 ? COL_WARN : COL_DIM);
  g->setTextDatum(textdatum_t::top_left);
  drawFit(g, buf, 16, CONT_Y + 92, 270);

  // Klima-Karte
  int cx = 300, cy = CONT_Y + 10, cw = UI_W - cx - 12, ch = 104;
  bool warn = d.haveSensor && !isnan(d.hum) && d.hum >= HUMIDITY_WARN;
  g->fillRoundRect(cx, cy, cw, ch, 10, COL_PANEL2);
  if (warn) { g->drawRoundRect(cx, cy, cw, ch, 10, COL_WARN); g->drawRoundRect(cx + 1, cy + 1, cw - 2, ch - 2, 9, COL_WARN); }
  g->setFont(F_SMALL); g->setTextColor(COL_DIM); g->setTextDatum(textdatum_t::top_left);
  g->drawString("Raumklima", cx + 12, cy + 8);
  if (d.haveSensor && !isnan(d.temp)) {
    char t[12]; fmtTemp(d.temp, t, sizeof(t));
    g->setFont(F_BIGNUM); g->setTextColor(COL_TEXT);
    g->drawString(t, cx + 12, cy + 30);
    int tw = g->textWidth(t);
    g->setFont(F_TEXT);
    g->drawString("°C", cx + 16 + tw, cy + 34);
    g->setFont(F_SMALL);
    if (warn) { g->setTextColor(COL_WARN); snprintf(buf, sizeof(buf), "%d%% · Lüften!", (int)lroundf(d.hum)); }
    else      { g->setTextColor(COL_DIM);  snprintf(buf, sizeof(buf), "Luftfeuchte %d%%", (int)lroundf(d.hum)); }
    g->drawString(buf, cx + 12, cy + 80);
  } else {
    g->setFont(F_SMALL); g->setTextColor(COL_DIM);
    g->drawString("kein Sensor", cx + 12, cy + 44);
  }

  // Als Nächstes
  int y0 = CONT_Y + 118;
  g->drawFastHLine(12, y0 - 6, UI_W - 24, COL_LINE);
  g->setFont(F_SMALL); g->setTextColor(COL_DIM); g->setTextDatum(textdatum_t::top_left);
  g->drawString("Als Nächstes", 16, y0);

  if (!d.haveData) {
    g->setFont(F_TEXT); g->setTextColor(COL_TEXT);
    drawFit(g, d.status[0] ? d.status : "Lade Termine ...", 16, y0 + 34, UI_W - 32);
    return;
  }

  int shown = 0;
  const int rowH = 29;
  time_t tomorrow = de, dayAfter = addDays(ds, 2);
  for (int i = 0; i < d.eventCount && shown < 3; i++) {
    const CalEvent& e = d.events[i];
    if (e.end <= now) continue;
    int ry = y0 + 20 + shown * rowH;
    char tl[32], hm[8];
    fmtHM(e.start, hm, sizeof(hm));
    struct tm st; localtime_r(&e.start, &st);
    bool isToday = e.start < de;
    bool isTomorrow = !isToday && e.start < dayAfter && e.start >= tomorrow;
    if (e.allDay) {
      if (isToday) snprintf(tl, sizeof(tl), "heute");
      else if (isTomorrow) snprintf(tl, sizeof(tl), "morgen");
      else snprintf(tl, sizeof(tl), "%s %d.%d.", WD_SHORT[st.tm_wday], st.tm_mday, st.tm_mon + 1);
    } else if (isToday) {
      if (e.start <= now) snprintf(tl, sizeof(tl), "jetzt");
      else snprintf(tl, sizeof(tl), "%s", hm);
    } else if (isTomorrow) snprintf(tl, sizeof(tl), "morgen %s", hm);
    else snprintf(tl, sizeof(tl), "%s %s", WD_SHORT[st.tm_wday], hm);

    g->fillRoundRect(16, ry + 5, 4, rowH - 10, 2, e.color ? e.color : COL_ACCENT);
    g->setFont(F_SMALL); g->setTextDatum(textdatum_t::middle_left);
    g->setTextColor(isToday ? COL_ACCENT : COL_DIM);
    g->drawString(tl, 28, ry + rowH / 2);
    g->setFont(F_TEXT); g->setTextColor(COL_TEXT);
    drawFit(g, e.title, 142, ry + rowH / 2, UI_W - 142 - 16);
    shown++;
  }
  if (shown == 0) {
    g->setFont(F_TEXT); g->setTextColor(COL_DIM); g->setTextDatum(textdatum_t::top_left);
    g->drawString("Keine Termine in den nächsten Tagen", 16, y0 + 30);
  }
}

// ---------- Seite: Aufgaben ----------

static void drawTasks(LovyanGFX* g, const AppData& d, UiState& ui, time_t now) {
  int contentH = d.taskCount * TASK_ROW;
  ui.maxScroll = contentH > CONT_H ? contentH - CONT_H : 0;
  if (ui.scrollTasks > ui.maxScroll) ui.scrollTasks = ui.maxScroll;
  if (ui.scrollTasks < 0) ui.scrollTasks = 0;

  if (!d.haveData) { drawCentered(g, d.status[0] ? d.status : "Lade Aufgaben ...", nullptr); return; }
  if (d.taskCount == 0) { drawCentered(g, "Alles erledigt!", "Neue Aufgaben legst du in Google Tasks an"); return; }

  g->setClipRect(0, CONT_Y, UI_W, CONT_H);
  for (int i = 0; i < d.taskCount; i++) {
    int y = CONT_Y + i * TASK_ROW - ui.scrollTasks;
    if (y + TASK_ROW < CONT_Y || y > TAB_Y) continue;
    const TaskItem& t = d.tasks[i];
    drawCheckbox(g, 16, y + (TASK_ROW - 28) / 2, t.doneLocal);

    char due[24]; uint32_t dc;
    taskDueLabel(t, now, due, sizeof(due), dc);
    int dueW = 0;
    if (due[0]) {
      g->setFont(F_SMALL); g->setTextDatum(textdatum_t::middle_right);
      g->setTextColor(t.doneLocal ? COL_DIM : dc);
      g->drawString(due, UI_W - 16, y + TASK_ROW / 2);
      dueW = g->textWidth(due) + 16;
    }
    g->setFont(F_TEXT); g->setTextDatum(textdatum_t::middle_left);
    g->setTextColor(t.doneLocal ? COL_DIM : COL_TEXT);
    char title[160];
    fitText(g, t.title, UI_W - 60 - 16 - dueW, title, sizeof(title));
    g->drawString(title, 60, y + TASK_ROW / 2);
    if (t.doneLocal) g->drawFastHLine(60, y + TASK_ROW / 2, g->textWidth(title), COL_DIM);
    g->drawFastHLine(60, y + TASK_ROW - 1, UI_W - 76, COL_LINE);
  }
  g->clearClipRect();
  drawScrollbar(g, ui.scrollTasks, contentH);
}

// ---------- Seite: Woche ----------

static void drawWeek(LovyanGFX* g, const AppData& d, UiState& ui, time_t now) {
  if (!d.haveData) { drawCentered(g, d.status[0] ? d.status : "Lade Termine ...", nullptr); ui.maxScroll = 0; return; }
  const int HDR = 34, ROW = 30, EMPTY = 28;
  time_t ds0 = dayStart(now);

  // Gesamthöhe berechnen
  int contentH = 0;
  for (int k = 0; k < 7; k++) {
    time_t ds = addDays(ds0, k), de = addDays(ds0, k + 1);
    int n = eventsOnDay(d, ds, de);
    contentH += HDR + (n ? n * ROW : EMPTY);
  }
  contentH += 6;
  ui.maxScroll = contentH > CONT_H ? contentH - CONT_H : 0;
  if (ui.scrollWeek > ui.maxScroll) ui.scrollWeek = ui.maxScroll;
  if (ui.scrollWeek < 0) ui.scrollWeek = 0;

  g->setClipRect(0, CONT_Y, UI_W, CONT_H);
  int y = CONT_Y + 4 - ui.scrollWeek;
  char buf[64], tl[24];
  for (int k = 0; k < 7; k++) {
    time_t ds = addDays(ds0, k), de = addDays(ds0, k + 1);
    struct tm tmv; localtime_r(&ds, &tmv);
    if (k == 0)      snprintf(buf, sizeof(buf), "Heute · %s %d.%d.",  WD_LONG[tmv.tm_wday], tmv.tm_mday, tmv.tm_mon + 1);
    else if (k == 1) snprintf(buf, sizeof(buf), "Morgen · %s %d.%d.", WD_LONG[tmv.tm_wday], tmv.tm_mday, tmv.tm_mon + 1);
    else             snprintf(buf, sizeof(buf), "%s %d.%d.",          WD_LONG[tmv.tm_wday], tmv.tm_mday, tmv.tm_mon + 1);
    if (y + HDR > CONT_Y && y < TAB_Y) {
      g->setFont(F_BOLD); g->setTextDatum(textdatum_t::middle_left);
      g->setTextColor(k == 0 ? COL_ACCENT : COL_TEXT);
      g->drawString(buf, 16, y + HDR / 2 + 2);
    }
    y += HDR;
    int n = 0;
    for (int i = 0; i < d.eventCount; i++) {
      const CalEvent& e = d.events[i];
      if (!(e.start < de && e.end > ds)) continue;
      n++;
      if (y + ROW > CONT_Y && y < TAB_Y) {
        bool past = (k == 0 && e.end <= now);
        g->fillRoundRect(16, y + 5, 4, ROW - 10, 2, e.color ? e.color : COL_ACCENT);
        eventTimeOnDay(e, ds, de, tl, sizeof(tl));
        g->setFont(F_SMALL); g->setTextDatum(textdatum_t::middle_left);
        g->setTextColor(COL_DIM);
        g->drawString(tl, 28, y + ROW / 2);
        g->setFont(F_TEXT); g->setTextColor(past ? COL_DIM : COL_TEXT);
        drawFit(g, e.title, 142, y + ROW / 2, UI_W - 142 - 16);
      }
      y += ROW;
    }
    if (n == 0) {
      if (y + EMPTY > CONT_Y && y < TAB_Y) {
        g->setFont(F_SMALL); g->setTextDatum(textdatum_t::middle_left); g->setTextColor(COL_DIM);
        g->drawString("keine Termine", 28, y + EMPTY / 2);
      }
      y += EMPTY;
    }
  }
  g->clearClipRect();
  drawScrollbar(g, ui.scrollWeek, contentH);
}

// ---------- Seite: Musik (Spotify) ----------

static LGFX_Sprite* g_cover = nullptr;   // 150x150, wird von außen gesetzt

// Geometrie der Bedienknöpfe (für Zeichnen und Antippen)
static const int MB_Y = CONT_Y + 172;
static const int MB_X[5] = {214, 284, 354, 416, 460};
static const int MB_R[5] = {24, 30, 24, 18, 18};

static void fmtMs(uint32_t ms, char* out, size_t n) {
  uint32_t s = ms / 1000;
  snprintf(out, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

static void drawIconPrev(LovyanGFX* g, int cx, int cy, uint32_t c) {
  g->fillRect(cx - 10, cy - 9, 3, 18, c);
  g->fillTriangle(cx - 6, cy, cx + 3, cy - 9, cx + 3, cy + 9, c);
  g->fillTriangle(cx + 2, cy, cx + 11, cy - 9, cx + 11, cy + 9, c);
}
static void drawIconNext(LovyanGFX* g, int cx, int cy, uint32_t c) {
  g->fillRect(cx + 8, cy - 9, 3, 18, c);
  g->fillTriangle(cx + 6, cy, cx - 3, cy - 9, cx - 3, cy + 9, c);
  g->fillTriangle(cx - 2, cy, cx - 11, cy - 9, cx - 11, cy + 9, c);
}

static void drawMusic(LovyanGFX* g, const AppData& d, uint32_t nowMs) {
  const MusicState& m = d.music;
  if (!m.configured) {
    drawCentered(g, "Spotify ist nicht verbunden", "Einrichtung: ANLEITUNG.md, Schritt 6");
    return;
  }
  if (!m.loaded) { drawCentered(g, "Lade Spotify ...", nullptr); return; }
  if (!m.active) {
    drawCentered(g, m.status[0] ? m.status : "Gerade läuft nichts",
                 "Starte Spotify auf Handy oder PC, dann steuerst du es hier");
    return;
  }

  // Cover
  const int cx = 16, cy = CONT_Y + 14, cs = 150;
  if (m.hasCover && g_cover) g_cover->pushSprite(g, cx, cy);
  else {
    g->fillRoundRect(cx, cy, cs, cs, 8, COL_PANEL2);
    g->fillCircle(cx + cs / 2, cy + cs / 2, 34, COL_LINE);
    g->fillCircle(cx + cs / 2, cy + cs / 2, 8, COL_PANEL2);
  }

  // Titel, Interpret, Gerät
  const int rx = 184, rw = UI_W - rx - 16;
  g->setTextDatum(textdatum_t::top_left);
  g->setFont(F_BOLD); g->setTextColor(COL_TEXT);
  drawFit(g, m.title, rx, CONT_Y + 16, rw);
  g->setFont(F_TEXT); g->setTextColor(COL_TEXT);
  drawFit(g, m.artist, rx, CONT_Y + 48, rw);
  g->setFont(F_SMALL); g->setTextColor(COL_DIM);
  char buf[128];
  if (m.device[0]) snprintf(buf, sizeof(buf), "%s · auf %s", m.album, m.device);
  else snprintf(buf, sizeof(buf), "%s", m.album);
  drawFit(g, buf, rx, CONT_Y + 78, rw);

  // Fortschritt
  uint32_t pos = m.progressMs + (m.playing ? (nowMs - m.fetchedAtMs) : 0);
  if (m.durationMs && pos > m.durationMs) pos = m.durationMs;
  int py = CONT_Y + 106;
  g->fillRoundRect(rx, py, rw, 5, 2, COL_LINE);
  if (m.durationMs) g->fillRoundRect(rx, py, (int)((uint64_t)rw * pos / m.durationMs), 5, 2, COL_GREEN);
  char a[12], b[12]; fmtMs(pos, a, sizeof(a)); fmtMs(m.durationMs, b, sizeof(b));
  g->setFont(F_SMALL); g->setTextColor(COL_DIM);
  g->setTextDatum(textdatum_t::top_left);  g->drawString(a, rx, py + 10);
  g->setTextDatum(textdatum_t::top_right); g->drawString(b, rx + rw, py + 10);

  // Knöpfe
  for (int i = 0; i < 5; i++) {
    uint32_t bg = (i == 1) ? COL_TEXT : COL_PANEL2;
    g->fillCircle(MB_X[i], MB_Y, MB_R[i], bg);
  }
  drawIconPrev(g, MB_X[0], MB_Y, COL_TEXT);
  if (m.playing) {
    g->fillRect(MB_X[1] - 9, MB_Y - 11, 6, 22, COL_BG);
    g->fillRect(MB_X[1] + 3, MB_Y - 11, 6, 22, COL_BG);
  } else {
    g->fillTriangle(MB_X[1] - 7, MB_Y - 12, MB_X[1] - 7, MB_Y + 12, MB_X[1] + 12, MB_Y, COL_BG);
  }
  drawIconNext(g, MB_X[2], MB_Y, COL_TEXT);
  g->fillRect(MB_X[3] - 7, MB_Y - 1, 14, 3, COL_TEXT);                     // leiser
  g->fillRect(MB_X[4] - 7, MB_Y - 1, 14, 3, COL_TEXT);                     // lauter
  g->fillRect(MB_X[4] - 1, MB_Y - 7, 3, 14, COL_TEXT);
  if (m.volume >= 0) {
    snprintf(buf, sizeof(buf), "%d%%", m.volume);
    g->setFont(F_SMALL); g->setTextColor(COL_DIM); g->setTextDatum(textdatum_t::bottom_center);
    g->drawString(buf, (MB_X[3] + MB_X[4]) / 2, MB_Y - 22);
  }
  if (m.status[0]) {   // z. B. Fehlermeldung einer Steuerung
    g->setFont(F_SMALL); g->setTextColor(COL_WARN); g->setTextDatum(textdatum_t::top_left);
    drawFit(g, m.status, 16, CONT_Y + 172, 170);
  }
}

// ---------- Erinnerung (Vollbild) ----------

static void drawReminder(LovyanGFX* g, const AppData& d, time_t now) {
  const ReminderState& r = d.rem;
  g->fillScreen(COL_BG);
  int x = 30, y = 36, w = UI_W - 60, h = UI_H - 72;
  g->fillRoundRect(x, y, w, h, 14, COL_PANEL2);
  g->drawRoundRect(x, y, w, h, 14, COL_ACCENT);
  g->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 13, COL_ACCENT);

  // Glocke
  int bx = x + 46, by = y + 52;
  g->fillCircle(bx, by - 4, 16, COL_ACCENT);
  g->fillRect(bx - 16, by - 4, 33, 14, COL_ACCENT);
  g->fillRoundRect(bx - 21, by + 8, 43, 6, 3, COL_ACCENT);
  g->fillCircle(bx, by + 19, 5, COL_ACCENT);

  char buf[96], hm1[8], hm2[8];
  long mins = (long)((r.start - now + 59) / 60);
  if (mins <= 0) snprintf(buf, sizeof(buf), "Jetzt");
  else if (mins == 1) snprintf(buf, sizeof(buf), "In 1 Minute");
  else snprintf(buf, sizeof(buf), "In %ld Minuten", mins);
  g->setTextDatum(textdatum_t::middle_left);
  g->setFont(F_BOLD); g->setTextColor(COL_ACCENT);
  g->drawString(buf, x + 86, by);

  g->setFont(F_BOLD); g->setTextColor(COL_TEXT);
  g->setTextDatum(textdatum_t::top_left);
  drawFit(g, r.title, x + 24, y + 104, w - 48);
  fmtHM(r.start, hm1, sizeof(hm1)); fmtHM(r.end, hm2, sizeof(hm2));
  snprintf(buf, sizeof(buf), "%s – %s Uhr", hm1, hm2);
  g->setFont(F_TEXT); g->setTextColor(COL_DIM);
  g->drawString(buf, x + 24, y + 142);

  g->setFont(F_SMALL); g->setTextColor(COL_DIM); g->setTextDatum(textdatum_t::bottom_center);
  g->drawString("Tippen zum Schließen", UI_W / 2, y + h - 14);
}

// ---------- Gesamtbild ----------

static void drawScreen(LovyanGFX* g, const AppData& d, UiState& ui, time_t now, uint32_t nowMs = 0) {
  if (d.rem.show) { drawReminder(g, d, now); return; }
  g->fillScreen(COL_BG);
  switch (ui.page) {
    case PAGE_TODAY: ui.maxScroll = 0; drawToday(g, d, now); break;
    case PAGE_TASKS: drawTasks(g, d, ui, now); break;
    case PAGE_WEEK:  drawWeek(g, d, ui, now); break;
    case PAGE_MUSIC: ui.maxScroll = 0; drawMusic(g, d, nowMs); break;
  }
  drawTopBar(g, d, ui, now);
  drawTabs(g, d, ui);
  if (d.toast[0] && (int32_t)(d.toastUntil - nowMs) > 0) {
    g->setFont(F_SMALL);
    int w = g->textWidth(d.toast) + 28; if (w > UI_W - 20) w = UI_W - 20;
    int x = (UI_W - w) / 2, y = TAB_Y - 40;
    g->fillRoundRect(x, y, w, 32, 8, COL_PANEL2);
    g->drawRoundRect(x, y, w, 32, 8, COL_ACCENT);
    g->setTextColor(COL_TEXT); g->setTextDatum(textdatum_t::middle_center);
    drawFit(g, d.toast, UI_W / 2, y + 16, w - 20);
  }
}

// ---------- Taps auswerten ----------

enum TapAction { TAP_NONE, TAP_PAGE, TAP_TOGGLE_TASK, TAP_REFRESH, TAP_DISMISS, TAP_TEST_SOUND, TAP_MUSIC };
struct TapResult { TapAction action; int index; };

static TapResult hitTest(const AppData& d, const UiState& ui, int x, int y) {
  if (d.rem.show) return { TAP_DISMISS, 0 };
  if (y >= TAB_Y) {
    int p = x / (UI_W / PAGE_COUNT); if (p > PAGE_COUNT - 1) p = PAGE_COUNT - 1;
    return { TAP_PAGE, p };
  }
  if (y < TOP_H) return { TAP_REFRESH, 0 };
  if (ui.page == PAGE_TODAY && x < 280 && y < CONT_Y + 90) return { TAP_TEST_SOUND, 0 };
  if (ui.page == PAGE_TASKS && x < 100) {
    int idx = (y - CONT_Y + ui.scrollTasks) / TASK_ROW;
    if (idx >= 0 && idx < d.taskCount) return { TAP_TOGGLE_TASK, idx };
  }
  if (ui.page == PAGE_MUSIC && d.music.active) {
    for (int i = 0; i < 5; i++) {
      int dx = x - MB_X[i], dy = y - MB_Y, r = MB_R[i] + 8;
      if (dx * dx + dy * dy <= r * r) return { TAP_MUSIC, i };
    }
  }
  return { TAP_NONE, 0 };
}

static int* scrollPtr(UiState& ui) {
  if (ui.page == PAGE_TASKS) return &ui.scrollTasks;
  if (ui.page == PAGE_WEEK)  return &ui.scrollWeek;
  return nullptr;
}
