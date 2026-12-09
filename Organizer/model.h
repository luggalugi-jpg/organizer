#pragma once
#include <time.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define MAX_EVENTS 60
#define MAX_TASKS  40

struct CalEvent {
  char     title[72];
  time_t   start;
  time_t   end;
  bool     allDay;
  uint32_t color;      // RGB888 der Kalenderfarbe
};

struct TaskItem {
  char     id[48];
  char     list[64];
  char     title[96];
  char     due[11];    // "2026-12-09" oder ""
  bool     doneLocal;  // am Display abgehakt
  bool     doneSent;   // an Google gemeldet
  uint32_t doneAtMs;   // wann abgehakt (für 4 s Rückgängig-Zeit)
};

struct MusicState {
  bool     configured = true;  // Spotify im Script eingerichtet
  bool     active     = false; // ein Gerät spielt / hat etwas geladen
  bool     playing    = false;
  bool     hasCover   = false;
  char     title[96]   = "";
  char     artist[96]  = "";
  char     album[96]   = "";
  char     device[48]  = "";
  char     trackId[48] = "";
  char     coverUrl[160] = "";
  uint32_t progressMs = 0;
  uint32_t durationMs = 0;
  uint32_t fetchedAtMs = 0;   // millis() beim Abruf (für den Fortschrittsbalken)
  int      volume = -1;
  char     status[72] = "";
  bool     loaded = false;     // schon einmal abgefragt
};

struct ReminderState {
  bool   show = false;
  char   title[72] = "";
  time_t start = 0;
  time_t end = 0;
};

struct AppData {
  CalEvent events[MAX_EVENTS];
  int      eventCount = 0;
  TaskItem tasks[MAX_TASKS];
  int      taskCount = 0;

  bool     haveData  = false;
  time_t   lastSync  = 0;
  bool     syncError = false;
  bool     syncing   = false;
  char     status[64] = "";   // Hinweis für die Statuszeile

  bool     wifiOk     = false;
  bool     haveSensor = false;
  float    temp = NAN;
  float    hum  = NAN;

  bool          soundOk = false;
  char          toast[80] = "";      // kurzer Hinweis unten (z. B. nach Update)
  uint32_t      toastUntil = 0;
  MusicState    music;
  ReminderState rem;
};

enum Page { PAGE_TODAY = 0, PAGE_TASKS = 1, PAGE_WEEK = 2, PAGE_MUSIC = 3 };
#define PAGE_COUNT 4

struct UiState {
  Page page       = PAGE_TODAY;
  int  scrollTasks = 0;   // Pixel
  int  scrollWeek  = 0;
  int  maxScroll   = 0;   // wird beim Zeichnen der aktuellen Seite gesetzt
};
