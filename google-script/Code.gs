/**
 * Organizer – Google Apps Script
 * Liefert Termine (Google Kalender) und offene Aufgaben (Google Tasks)
 * als kleine JSON-Liste an den ESP32 und hakt Aufgaben ab.
 *
 * Einrichtung: siehe ANLEITUNG.md, Schritt 2.
 */

// ===== EINSTELLUNGEN =====================================================

// Geheimes Wort, das auch in config.h im Sketch stehen muss.
// Nur wer dieses Wort kennt, kann deine Termine abrufen.
// Bitte ändern! Nur Buchstaben und Ziffern, mindestens 16 Zeichen.
const TOKEN = 'HIER-DEIN-GEHEIMES-WORT';

// Wie viele Tage im Voraus (heute mitgezählt) Termine geladen werden.
const DAYS_AHEAD = 7;

// Leer lassen = alle Kalender, die in Google Kalender eingeblendet sind.
// Oder gezielt Kalender-IDs eintragen, z. B. ['deine.adresse@gmail.com'].
const CALENDAR_IDS = [];

// ---- Spotify (optional, siehe ANLEITUNG.md, Schritt 6) ----
// Aus dem Spotify Developer Dashboard (Settings deiner App).
// Das Client Secret ist nicht nötig (Anmeldung per PKCE) und bleibt leer.
const SPOTIFY_CLIENT_ID     = '';
const SPOTIFY_CLIENT_SECRET = '';
// Deine Web-App-URL (endet auf /exec). Muss genauso als
// "Redirect URI" in der Spotify-App eingetragen sein.
const SPOTIFY_REDIRECT      = '';

// Höchstzahlen, damit die Antwort für den ESP32 klein bleibt.
const MAX_EVENTS = 60;
const MAX_TASKS = 40;

// ========================================================================

function doGet(e) {
  const p = (e && e.parameter) || {};

  // Rücksprung vom Spotify-Login (state enthält das geheime Wort)
  if ((p.code || p.error) && p.state) {
    return spotifyCallback_(p);
  }

  if (p.token !== TOKEN) {
    return json_({ ok: false, error: 'unauthorized' });
  }
  try {
    if (p.action === 'done') {
      return json_(markDone_(p.list, p.id));
    }
    if (p.action === 'spotify') {
      return json_(spotifyAccess_());
    }
    return json_(buildData_());
  } catch (err) {
    return json_({ ok: false, error: String(err) });
  }
}

function buildData_() {
  const now = new Date();
  const start = new Date(now.getFullYear(), now.getMonth(), now.getDate());
  const end = new Date(start.getTime() + DAYS_AHEAD * 24 * 3600 * 1000);

  // ---- Termine ----
  let calendars;
  if (CALENDAR_IDS.length > 0) {
    calendars = CALENDAR_IDS.map(function (id) { return CalendarApp.getCalendarById(id); })
                            .filter(function (c) { return c; });
  } else {
    calendars = CalendarApp.getAllCalendars().filter(function (c) {
      return c.isSelected() && !c.isHidden();
    });
  }

  let events = [];
  calendars.forEach(function (cal) {
    const color = cal.getColor();
    cal.getEvents(start, end).forEach(function (ev) {
      // Abgesagte Einladungen überspringen
      try {
        if (ev.getMyStatus() === CalendarApp.GuestStatus.NO) return;
      } catch (ignore) {}
      events.push({
        t: ev.getTitle() || '(ohne Titel)',
        s: Math.floor(ev.getStartTime().getTime() / 1000),
        e: Math.floor(ev.getEndTime().getTime() / 1000),
        a: ev.isAllDayEvent() ? 1 : 0,
        c: color
      });
    });
  });
  events.sort(function (x, y) { return x.s - y.s || (y.a - x.a); });
  events = events.slice(0, MAX_EVENTS);

  // ---- Aufgaben (Google Tasks) ----
  let tasks = [];
  const lists = (Tasks.Tasklists.list({ maxResults: 20 }).items) || [];
  lists.forEach(function (list) {
    let pageToken = null;
    do {
      const res = Tasks.Tasks.list(list.id, {
        showCompleted: false,
        showHidden: false,
        maxResults: 100,
        pageToken: pageToken
      });
      (res.items || []).forEach(function (t) {
        if (!t.title || t.status === 'completed') return;
        tasks.push({
          id: t.id,
          l: list.id,
          t: t.title,
          d: t.due ? t.due.substring(0, 10) : ''   // "2026-12-09" oder leer
        });
      });
      pageToken = res.nextPageToken;
    } while (pageToken && tasks.length < MAX_TASKS * 2);
  });
  // Mit Datum zuerst (früheste oben), dann ohne Datum
  tasks.sort(function (x, y) {
    if (x.d && !y.d) return -1;
    if (!x.d && y.d) return 1;
    return x.d < y.d ? -1 : (x.d > y.d ? 1 : 0);
  });
  tasks = tasks.slice(0, MAX_TASKS);

  return {
    ok: true,
    now: Math.floor(now.getTime() / 1000),
    tz: Session.getScriptTimeZone(),
    events: events,
    tasks: tasks
  };
}

function markDone_(listId, taskId) {
  if (!listId || !taskId) return { ok: false, error: 'missing id' };
  Tasks.Tasks.patch({ status: 'completed' }, listId, taskId);
  return { ok: true };
}

// ===================== Spotify =====================
// Anmeldung per PKCE: ein Client Secret wird nicht gebraucht.
// (Ist SPOTIFY_CLIENT_SECRET trotzdem eingetragen, wird es mitbenutzt.)

const SPOTIFY_SCOPES = 'user-read-playback-state user-modify-playback-state user-read-currently-playing';

function spotifyToken_(payload) {
  const opt = { method: 'post', payload: payload, muteHttpExceptions: true };
  if (SPOTIFY_CLIENT_SECRET) {
    opt.headers = { Authorization: 'Basic ' + Utilities.base64Encode(SPOTIFY_CLIENT_ID + ':' + SPOTIFY_CLIENT_SECRET) };
  } else {
    payload.client_id = SPOTIFY_CLIENT_ID;
  }
  const res = UrlFetchApp.fetch('https://accounts.spotify.com/api/token', opt);
  return { text: res.getContentText(), data: JSON.parse(res.getContentText() || '{}') };
}

/**
 * Diese Funktion im Editor auswählen und "Ausführen".
 * Den Link aus dem Ausführungsprotokoll im Browser öffnen und bei Spotify zustimmen.
 */
function spotifyLogin() {
  if (!SPOTIFY_CLIENT_ID || !SPOTIFY_REDIRECT) {
    Logger.log('Bitte zuerst SPOTIFY_CLIENT_ID und SPOTIFY_REDIRECT oben eintragen.');
    return;
  }
  const verifier = Utilities.getUuid().replace(/-/g, '') + Utilities.getUuid().replace(/-/g, '');
  PropertiesService.getScriptProperties().setProperty('SPOTIFY_VERIFIER', verifier);
  const digest = Utilities.computeDigest(Utilities.DigestAlgorithm.SHA_256, verifier, Utilities.Charset.US_ASCII);
  const challenge = Utilities.base64EncodeWebSafe(digest).replace(/=+$/, '');
  const url = 'https://accounts.spotify.com/authorize' +
    '?client_id=' + encodeURIComponent(SPOTIFY_CLIENT_ID) +
    '&response_type=code' +
    '&redirect_uri=' + encodeURIComponent(SPOTIFY_REDIRECT) +
    '&scope=' + encodeURIComponent(SPOTIFY_SCOPES) +
    '&code_challenge_method=S256&code_challenge=' + challenge +
    '&state=' + encodeURIComponent(TOKEN);
  Logger.log('Diesen Link im Browser öffnen:\n' + url);
}

function spotifyCallback_(p) {
  if (p.state !== TOKEN) {
    return HtmlService.createHtmlOutput('<h2>Ungültige Anfrage</h2>');
  }
  if (p.error) {
    return HtmlService.createHtmlOutput('<h2>Spotify-Login abgebrochen: ' + p.error + '</h2>');
  }
  const props = PropertiesService.getScriptProperties();
  const payload = { grant_type: 'authorization_code', code: p.code, redirect_uri: SPOTIFY_REDIRECT };
  const verifier = props.getProperty('SPOTIFY_VERIFIER');
  if (verifier) payload.code_verifier = verifier;
  const r = spotifyToken_(payload);
  if (!r.data.refresh_token) {
    return HtmlService.createHtmlOutput('<h2>Fehler beim Verbinden</h2><pre>' + r.text + '</pre>');
  }
  props.setProperty('SPOTIFY_REFRESH', r.data.refresh_token);
  props.deleteProperty('SPOTIFY_VERIFIER');
  CacheService.getScriptCache().put('sp_at', r.data.access_token, Math.max(60, (r.data.expires_in || 3600) - 120));
  return HtmlService.createHtmlOutput(
    '<div style="font-family:sans-serif;padding:24px"><h2>Spotify ist verbunden ✓</h2>' +
    '<p>Du kannst dieses Fenster schließen. Der Organizer zeigt die Musik jetzt auf der Seite „Musik“.</p></div>');
}

// Liefert dem ESP32 ein gültiges Zugriffs-Token (läuft nach ca. 1 Stunde ab)
function spotifyAccess_() {
  if (!SPOTIFY_CLIENT_ID) return { ok: false, error: 'not_configured' };
  const props = PropertiesService.getScriptProperties();
  const refresh = props.getProperty('SPOTIFY_REFRESH');
  if (!refresh) return { ok: false, error: 'not_connected' };

  const cache = CacheService.getScriptCache();
  const cached = cache.get('sp_at');
  if (cached) return { ok: true, access_token: cached, expires_in: 600 };

  const r = spotifyToken_({ grant_type: 'refresh_token', refresh_token: refresh });
  if (!r.data.access_token) return { ok: false, error: 'refresh_failed' };
  if (r.data.refresh_token) props.setProperty('SPOTIFY_REFRESH', r.data.refresh_token);
  const ttl = Math.max(60, (r.data.expires_in || 3600) - 120);
  cache.put('sp_at', r.data.access_token, ttl);
  return { ok: true, access_token: r.data.access_token, expires_in: ttl };
}

function json_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj))
                       .setMimeType(ContentService.MimeType.JSON);
}

/**
 * Zum Testen im Editor: Funktion "test" auswählen und auf "Ausführen" klicken.
 * Beim ersten Mal fragt Google nach den Berechtigungen.
 * Im Ausführungsprotokoll siehst du dann, was der Organizer bekommen würde.
 */
function test() {
  const data = buildData_();
  Logger.log('Zeitzone: ' + data.tz);
  Logger.log(data.events.length + ' Termine, ' + data.tasks.length + ' Aufgaben');
  Logger.log(JSON.stringify(data, null, 2).substring(0, 3000));
}
