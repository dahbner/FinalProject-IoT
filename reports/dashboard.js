// SmartLoft dashboard (RF17, RF18).
//
// Loads data/data.js, which sets window.SMARTLOFT_DATA = { exportedAt,
// source, items: [...] }; a script (not fetch) so the page also opens from
// the disk (file://). The items are smartloft-data items as the data Lambda stores
// them (thingName, timestamp, event, origin, gasPct, window, mode, light*,
// lightNames, presence, storedTs...). Every report carries the full state of
// its board, so the time spent in a state is the time from one item to the
// next of the same Thing. Filters (Thing and date range) live in the URL
// hash, so the automatic reload keeps them.
"use strict";

const CONFIG = {
  HEARTBEAT_PERIOD_MS: 60000,    // Board report period, config_common.h [ms]
  // A gap longer than 2.5 heartbeats means the board was not reporting: the
  // state is not extended into it, and the board shows as offline [ms].
  OFFLINE_AFTER_MS: 150000,
  RELOAD_PERIOD_MS: 60000,       // Automatic page reload period (RF18) [ms]
  MAX_DAY_COLUMNS: 31,           // Days drawn in the daily alarm chart
  RECENT_ALARMS: 8,              // Rows in the alarm table
  HOUR_LABEL_EVERY: 3,           // Axis label every N hours in the hourly chart
  RESIZE_DEBOUNCE_MS: 150,       // Redraw delay after a window resize [ms]
};
const MS_PER_SECOND = 1000;
const MS_PER_MINUTE = 60000;
const MS_PER_HOUR = 3600000;
const MS_PER_DAY = 86400000;
const HOURS_PER_DAY = 24;
const PERCENT = 100;

const ORIGINS = ["voice", "edge", "cloud", "boot"];
const ORIGIN_LABELS = {
  voice: "Voz (Alexa)", edge: "Borde (sensores)", cloud: "Nube (C1)", boot: "Arranque",
};
// Same defaults as config::light_names in include/config_lights.h.
const DEFAULT_LIGHT_NAMES = {
  kitchen: "cocina", bedroom: "habitación", living: "sala", bathroom: "baño",
  desk: "escritorio", dining: "comedor",
};
const LIGHT_ATTRIBUTE = /^light([A-Z][A-Za-z]*)$/;  // lightKitchen -> kitchen
const LIGHT_NAMES_ATTRIBUTE = "lightNames";
const WEEKDAYS = ["Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"];
const PRESETS_MS = { hour: MS_PER_HOUR, day: MS_PER_DAY, week: 7 * MS_PER_DAY };

const DATA_SCRIPT = "data/data.js";
let DATA = null;
const $ = (id) => document.getElementById(id);

// ---------- Data preparation ----------

/** Items sorted by time and grouped by Thing; numbers forced to numbers. */
function prepare(data) {
  const items = (data.items || [])
    .filter((item) => item.thingName && item.timestamp !== undefined)
    .map((item) => ({ ...item, timestamp: Number(item.timestamp), storedTs: Number(item.storedTs ?? item.timestamp) }))
    .sort((a, b) => a.timestamp - b.timestamp);
  const byThing = new Map();
  for (const item of items) {
    if (!byThing.has(item.thingName)) byThing.set(item.thingName, []);
    byThing.get(item.thingName).push(item);
  }
  const first = items.length ? items[0].timestamp : Date.now();
  const exportedAt = Number(data.exportedAt) || (items.length ? items[items.length - 1].storedTs : Date.now());
  return { items, byThing, first, exportedAt };
}

const isVent = (item) => item.place === "vent" || item.thingName.endsWith("-vent");
const isLights = (item) => item.place === "lights" || item.thingName.endsWith("-lights");

/**
 * Time slices of one Thing inside [from, to]. Each item holds its state until
 * the next item, at most OFFLINE_AFTER_MS, and never past the export time.
 */
function slices(thingItems, from, to, endLimit) {
  const out = [];
  for (let i = 0; i < thingItems.length; i++) {
    const item = thingItems[i];
    const next = i + 1 < thingItems.length ? thingItems[i + 1].timestamp : endLimit;
    const start = Math.max(item.timestamp, from);
    const end = Math.min(next, item.timestamp + CONFIG.OFFLINE_AFTER_MS, endLimit, to);
    if (end > start) out.push({ item, start, end });
  }
  return out;
}

const totalTime = (parts, test) =>
  parts.reduce((sum, part) => sum + (test(part.item) ? part.end - part.start : 0), 0);

// ---------- Formatting ----------

function formatDuration(ms) {
  if (!ms) return "0 min";
  const minutes = Math.round(ms / MS_PER_MINUTE);
  if (minutes < 1) return `${Math.round(ms / MS_PER_SECOND)} s`;
  if (minutes < 60) return `${minutes} min`;
  const hours = Math.floor(minutes / 60);
  const rest = minutes % 60;
  return rest ? `${hours} h ${rest} min` : `${hours} h`;
}

const pad2 = (n) => String(n).padStart(2, "0");
const formatTime = (ms) => { const d = new Date(ms); return `${pad2(d.getHours())}:${pad2(d.getMinutes())}`; };
const formatDate = (ms) => { const d = new Date(ms); return `${pad2(d.getDate())}/${pad2(d.getMonth() + 1)}`; };
const formatDateTime = (ms) => `${WEEKDAYS[new Date(ms).getDay()]} ${formatDate(ms)} ${formatTime(ms)}`;
const dayKey = (ms) => { const d = new Date(ms); return `${d.getFullYear()}-${pad2(d.getMonth() + 1)}-${pad2(d.getDate())}`; };
const startOfDay = (ms) => { const d = new Date(ms); d.setHours(0, 0, 0, 0); return d.getTime(); };

/** datetime-local value (local time, minutes) <-> epoch ms. */
const toInputValue = (ms) => { const d = new Date(ms); return `${dayKey(ms)}T${pad2(d.getHours())}:${pad2(d.getMinutes())}`; };
const fromInputValue = (text) => (text ? new Date(text).getTime() : NaN);

function setText(id, text) { $(id).textContent = text; }

// ---------- SVG charts (same style as docs/mockups/charts.js) ----------

const SVG_NS = "http://www.w3.org/2000/svg";

function el(name, attrs, text) {
  const node = document.createElementNS(SVG_NS, name);
  for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
  if (text !== undefined) node.textContent = text;
  return node;
}

/** Axis maximum: the data maximum rounded up to 1, 2 or 5 x 10^n. */
function niceMax(value) {
  if (value <= 0) return 1;
  const power = 10 ** Math.floor(Math.log10(value));
  for (const step of [1, 2, 5, 10]) if (step * power >= value) return step * power;
  return value;
}

function showEmpty(target, text) {
  target.replaceChildren();
  const div = document.createElement("div");
  div.className = "empty";
  div.textContent = text;
  target.append(div);
}

/** Vertical bars from the baseline; `tops` are the labels above each bar. */
function columnChart(target, { labels, values, tops, color, height = 210, labelEvery = 1, tooltip }) {
  target.replaceChildren();
  const width = target.clientWidth || 600;
  const pad = { l: 34, r: 8, t: 20, b: 26 };
  const max = niceMax(Math.max(...values));
  const svg = el("svg", { width, height });
  const plotH = height - pad.t - pad.b;
  const step = (width - pad.l - pad.r) / labels.length;
  const barW = Math.min(46, step * 0.65);
  // niceMax gives 1, 2 or 5 x 10^n: up to 5 the ticks are whole units, above it 5 steps.
  const ticks = max <= 5 ? max : 5;
  for (let i = 0; i <= ticks; i++) {
    const v = (max / ticks) * i;
    const y = pad.t + plotH - (v / max) * plotH;
    svg.append(el("line", { x1: pad.l, x2: width - pad.r, y1: y, y2: y, stroke: "var(--grid)" }));
    svg.append(el("text", { x: pad.l - 6, y: y + 4, "text-anchor": "end", class: "axis" }, Number.isInteger(v) ? v : v.toFixed(1)));
  }
  labels.forEach((name, i) => {
    const x = pad.l + step * i + (step - barW) / 2;
    const h = (values[i] / max) * plotH;
    const y = pad.t + plotH - h;
    if (h > 0) {
      const r = Math.min(4, h);
      const bar = el("path", {
        d: `M${x},${y + h} V${y + r} Q${x},${y} ${x + r},${y} H${x + barW - r} Q${x + barW},${y} ${x + barW},${y + r} V${y + h} Z`,
        fill: color,
      });
      if (tooltip) bar.append(el("title", {}, tooltip(i)));
      svg.append(bar);
      if (tops && tops[i]) svg.append(el("text", { x: x + barW / 2, y: y - 5, "text-anchor": "middle", class: "val" }, tops[i]));
    }
    if (i % labelEvery === 0) {
      svg.append(el("text", { x: x + barW / 2, y: height - 8, "text-anchor": "middle", class: "axis" }, name));
    }
  });
  target.append(svg);
}

/** Horizontal bars, one row per category, value label at the end. */
function barChart(target, { labels, values, texts, color }) {
  target.replaceChildren();
  const width = target.clientWidth || 600;
  const rowH = 34, padL = 130, padR = 90;
  const max = Math.max(...values) || 1;
  const svg = el("svg", { width, height: rowH * labels.length + 6 });
  labels.forEach((name, i) => {
    const y = i * rowH + 6;
    const w = (values[i] / max) * (width - padL - padR);
    svg.append(el("text", { x: padL - 10, y: y + 17, "text-anchor": "end", class: "axis" }, name));
    svg.append(el("rect", { x: padL, y, width: Math.max(w, 2), height: 22, rx: 4, fill: color }));
    svg.append(el("text", { x: padL + w + 8, y: y + 16, class: "val" }, texts[i]));
  });
  target.append(svg);
}

function table(target, headers, rows) {
  target.replaceChildren();
  const tableEl = document.createElement("table");
  const head = tableEl.insertRow();
  for (const text of headers) {
    const th = document.createElement("th");
    th.textContent = text;
    head.append(th);
  }
  for (const row of rows) {
    const tr = tableEl.insertRow();
    for (const cell of row) {
      const td = tr.insertCell();
      if (typeof cell === "object" && cell !== null) {
        td.textContent = cell.text;
        if (cell.className) td.className = cell.className;
      } else {
        td.textContent = cell;
      }
    }
  }
  target.append(tableEl);
}

// ---------- Indicators ----------

/** Pairs gas_alarm_on with the next gas_alarm_off of the same Thing. */
function gasAlarms(thingItems) {
  const alarms = [];
  let open = null;
  for (const item of thingItems) {
    if (item.event === "gas_alarm_on" && !open) {
      open = {
        start: item.timestamp, end: null, peak: Number(item.gasPct) || 0, mode: item.mode,
        openedBy: item.window === "open" ? "ya abierta" : null,
      };
      alarms.push(open);
    } else if (open) {
      if (item.gasPct !== undefined) open.peak = Math.max(open.peak, Number(item.gasPct));
      if (item.event === "window_changed" && item.window === "open" && !open.openedBy) open.openedBy = item.origin;
      if (item.event === "gas_alarm_off") { open.end = item.timestamp; open = null; }
    }
  }
  return alarms;
}

/** Light names in force at `at`: the last item before it that carries them. */
function lightNamesAt(thingItems, at) {
  for (let i = thingItems.length - 1; i >= 0; i--) {
    const item = thingItems[i];
    if (item.timestamp <= at && item[LIGHT_NAMES_ATTRIBUTE]) return item[LIGHT_NAMES_ATTRIBUTE];
  }
  return {};
}

function lightLabel(zone, names) {
  const name = names[`light_${zone}`] ?? names[zone] ?? DEFAULT_LIGHT_NAMES[zone] ?? zone;
  return name.charAt(0).toUpperCase() + name.slice(1);
}

function render(model, filter) {
  const { byThing, exportedAt } = model;
  const { from, to } = filter;
  const things = [...byThing.keys()].filter((thing) => filter.thing === "all" || thing === filter.thing);
  const inRange = (item) => item.timestamp >= from && item.timestamp <= to;
  const ventThings = things.filter((thing) => isVent(byThing.get(thing)[0]));
  const lightThings = things.filter((thing) => isLights(byThing.get(thing)[0]));
  const ventItems = ventThings.flatMap((thing) => byThing.get(thing).filter(inRange));
  const ventParts = ventThings.flatMap((thing) => slices(byThing.get(thing), from, to, exportedAt));

  // Gas alarms (count, peak, per day, recent).
  const alarms = ventThings.flatMap((thing) => gasAlarms(byThing.get(thing)))
    .filter((alarm) => alarm.start >= from && alarm.start <= to)
    .sort((a, b) => b.start - a.start);
  const gasValues = ventItems.map((item) => Number(item.gasPct)).filter((v) => !Number.isNaN(v));
  const peak = gasValues.length ? Math.max(...gasValues) : null;
  if (!ventThings.length) {
    setText("alarmCount", "—"); setText("alarmNote", "La placa de ventilación no está en el filtro");
  } else {
    setText("alarmCount", alarms.length);
    setText("alarmNote", peak === null ? "Sin lecturas de gas en el rango" : `Pico de gas: ${peak.toFixed(1)} %`);
  }

  const dayCount = Math.min(CONFIG.MAX_DAY_COLUMNS,
    Math.round((startOfDay(Math.min(to, exportedAt)) - startOfDay(from)) / MS_PER_DAY) + 1);
  const days = [];
  for (let i = dayCount - 1; i >= 0; i--) {
    const d = new Date(startOfDay(Math.min(to, exportedAt)));
    d.setDate(d.getDate() - i);
    days.push(d.getTime());
  }
  const perDay = days.map((day) => alarms.filter((alarm) => dayKey(alarm.start) === dayKey(day)).length);
  const peakPerDay = days.map((day) => {
    const values = ventItems.filter((item) => dayKey(item.timestamp) === dayKey(day)).map((item) => Number(item.gasPct) || 0);
    return values.length ? Math.max(...values) : null;
  });
  if (!ventThings.length || !days.length) {
    showEmpty($("alarmsPerDay"), "Sin datos de la placa de ventilación en el filtro.");
  } else {
    columnChart($("alarmsPerDay"), {
      labels: days.map((day) => `${WEEKDAYS[new Date(day).getDay()]} ${formatDate(day)}`),
      values: perDay,
      tops: perDay.map((n, i) => (n ? `${n} · ${peakPerDay[i].toFixed(0)} %` : "")),
      color: "var(--series-1)",
      labelEvery: Math.ceil(days.length / 10),
      tooltip: (i) => `${perDay[i]} alarmas, pico ${peakPerDay[i] === null ? "—" : peakPerDay[i].toFixed(1) + " %"}`,
    });
  }
  if (!alarms.length) {
    showEmpty($("alarmTable"), "No hubo alarmas de gas en el rango.");
  } else {
    table($("alarmTable"), ["Inicio", "Duración", "Pico", "Abrió", "Modo"],
      alarms.slice(0, CONFIG.RECENT_ALARMS).map((alarm) => [
        formatDateTime(alarm.start),
        alarm.end === null ? "en curso" : formatDuration(alarm.end - alarm.start),
        `${alarm.peak.toFixed(1)} %`,
        alarm.openedBy ?? "—",
        alarm.mode ?? "—",
      ]));
  }

  // Window open time and manual mode time.
  const observedVent = totalTime(ventParts, () => true);
  const openMs = totalTime(ventParts, (item) => item.window === "open");
  const manualMs = totalTime(ventParts, (item) => item.mode === "manual");
  const openings = ventItems.filter((item) => item.event === "window_changed" && item.window === "open").length;
  setText("windowOpen", ventThings.length ? formatDuration(openMs) : "—");
  setText("windowNote", ventThings.length ? `${openings} aperturas en el rango` : "");
  setText("manualTime", ventThings.length ? formatDuration(manualMs) : "—");
  setText("manualNote", observedVent
    ? `${Math.round((manualMs / observedVent) * PERCENT)} % de ${formatDuration(observedVent)} con datos` : "");

  // C1: the cloud rule forced "auto".
  const cloudChanges = ventItems.filter((item) => item.event === "mode_changed" && item.origin === "cloud");
  setText("cloudCount", ventThings.length ? cloudChanges.length : "—");
  setText("cloudNote", cloudChanges.length
    ? `Última: ${formatDateTime(cloudChanges[cloudChanges.length - 1].timestamp)}`
    : "La Nube no cambió el modo en el rango");

  // Light on time, with the names in force at the end of the range.
  const lightZones = new Map();
  for (const thing of lightThings) {
    const thingItems = byThing.get(thing);
    const names = lightNamesAt(thingItems, to);
    const parts = slices(thingItems, from, to, exportedAt);
    for (const item of thingItems) {
      for (const key of Object.keys(item)) {
        const match = LIGHT_ATTRIBUTE.exec(key);
        if (!match || key === LIGHT_NAMES_ATTRIBUTE) continue;
        const zone = match[1].charAt(0).toLowerCase() + match[1].slice(1);
        if (!lightZones.has(zone)) lightZones.set(zone, { label: lightLabel(zone, names), key, ms: 0 });
      }
    }
    for (const zone of lightZones.values()) zone.ms += totalTime(parts, (item) => item[zone.key] === "on");
  }
  const zones = [...lightZones.values()].sort((a, b) => b.ms - a.ms);
  if (!zones.length) {
    showEmpty($("lightTime"), "Sin datos de la placa de luces en el filtro.");
  } else {
    barChart($("lightTime"), {
      labels: zones.map((zone) => zone.label),
      values: zones.map((zone) => zone.ms),
      texts: zones.map((zone) => formatDuration(zone.ms)),
      color: "var(--series-3)",
    });
  }

  // Presences by local hour.
  const presences = lightThings.flatMap((thing) => byThing.get(thing).filter(inRange))
    .filter((item) => item.event === "presence_detected");
  if (!lightThings.length) {
    showEmpty($("presenceByHour"), "Sin datos de la placa de luces en el filtro.");
  } else {
    const perHour = Array.from({ length: HOURS_PER_DAY }, () => 0);
    for (const item of presences) perHour[new Date(item.timestamp).getHours()]++;
    columnChart($("presenceByHour"), {
      labels: perHour.map((_, hour) => `${pad2(hour)}h`),
      values: perHour,
      tops: perHour.map((n) => (n ? String(n) : "")),
      color: "var(--series-2)",
      labelEvery: CONFIG.HOUR_LABEL_EVERY,
      tooltip: (hour) => `${pad2(hour)}:00–${pad2(hour)}:59 · ${perHour[hour]} presencias`,
    });
  }

  // Events by origin (readings such as heartbeat are not events).
  const events = things.flatMap((thing) => byThing.get(thing).filter(inRange))
    .filter((item) => item.recordType === "event");
  const perOrigin = ORIGINS.map((origin) => events.filter((item) => item.origin === origin).length);
  if (!events.length) {
    showEmpty($("eventsByOrigin"), "No hay eventos en el rango.");
  } else {
    barChart($("eventsByOrigin"), {
      labels: ORIGINS.map((origin) => ORIGIN_LABELS[origin]),
      values: perOrigin,
      texts: perOrigin.map((n) => `${n} (${Math.round((n / events.length) * PERCENT)} %)`),
      color: "var(--series-1)",
    });
  }

  // Last connection per board (O8): latest item of each Thing, whatever the range.
  setText("offlineRule", `«Sin conexión» si no reportó en los ${CONFIG.OFFLINE_AFTER_MS / MS_PER_SECOND} s `
    + `previos a la exportación (cada placa reporta al menos cada ${CONFIG.HEARTBEAT_PERIOD_MS / MS_PER_SECOND} s)`);
  table($("lastSeen"), ["Placa", "Último reporte", "Antigüedad", "Estado"], things.map((thing) => {
    const thingItems = byThing.get(thing);
    const last = thingItems[thingItems.length - 1];
    const age = Math.max(0, exportedAt - last.storedTs);
    const online = age <= CONFIG.OFFLINE_AFTER_MS;
    return [thing, formatDateTime(last.storedTs), formatDuration(age),
      { text: online ? "En línea" : "Sin conexión", className: online ? "status-online" : "status-offline" }];
  }));
}

// ---------- Filters, badges and reload ----------

function readHash(model) {
  const params = new URLSearchParams(location.hash.slice(1));
  const from = Number(params.get("from"));
  const to = Number(params.get("to"));
  return {
    thing: params.get("thing") || "all",
    from: Number.isFinite(from) && from > 0 ? from : model.first,
    to: Number.isFinite(to) && to > 0 ? to : model.exportedAt,
    auto: params.get("auto") !== "0",
    preset: params.get("preset") || "",
  };
}

function writeHash(filter) {
  const params = new URLSearchParams({ thing: filter.thing, auto: filter.auto ? "1" : "0" });
  if (filter.preset) params.set("preset", filter.preset);
  else { params.set("from", filter.from); params.set("to", filter.to); }
  history.replaceState(null, "", `#${params}`);
}

/** A preset is relative to the export time, so it follows new data on reload. */
function applyPreset(model, filter) {
  if (filter.preset === "all") { filter.from = model.first; filter.to = model.exportedAt; }
  else if (PRESETS_MS[filter.preset]) { filter.to = model.exportedAt; filter.from = model.exportedAt - PRESETS_MS[filter.preset]; }
}

function updateBadges(model) {
  const age = Date.now() - model.exportedAt;
  const badge = $("exportedBadge");
  badge.textContent = `Exportado: ${formatDateTime(model.exportedAt)} (hace ${formatDuration(age)})`;
  badge.classList.toggle("stale", age > 2 * CONFIG.RELOAD_PERIOD_MS);
  const lastStored = model.items.reduce((max, item) => Math.max(max, item.storedTs), 0);
  $("lastDataBadge").textContent = lastStored ? `Último dato guardado: ${formatDateTime(lastStored)}` : "";
}

function main() {
  if (!DATA) {
    $("noData").hidden = false;
    $("dashboard").hidden = true;
    $("filters").hidden = true;
    return;
  }
  const model = prepare(DATA);
  const filter = readHash(model);
  applyPreset(model, filter);

  const select = $("thingFilter");
  select.append(new Option("Todas las placas", "all"));
  for (const thing of model.byThing.keys()) select.append(new Option(thing, thing));
  if (![...select.options].some((option) => option.value === filter.thing)) filter.thing = "all";
  select.value = filter.thing;
  $("autoReload").checked = filter.auto;
  setText("reloadSeconds", CONFIG.RELOAD_PERIOD_MS / MS_PER_SECOND);

  const refresh = () => {
    $("fromFilter").value = toInputValue(filter.from);
    $("toFilter").value = toInputValue(filter.to);
    writeHash(filter);
    render(model, filter);
  };

  select.addEventListener("change", () => { filter.thing = select.value; refresh(); });
  for (const id of ["fromFilter", "toFilter"]) {
    $(id).addEventListener("change", () => {
      const from = fromInputValue($("fromFilter").value);
      const to = fromInputValue($("toFilter").value);
      if (Number.isNaN(from) || Number.isNaN(to) || from >= to) return;  // Keep the last valid range
      // The input has minute resolution: the end includes its whole minute.
      Object.assign(filter, { from, to: to + MS_PER_MINUTE - 1, preset: "" });
      refresh();
    });
  }
  for (const button of document.querySelectorAll("[data-preset]")) {
    button.addEventListener("click", () => { filter.preset = button.dataset.preset; applyPreset(model, filter); refresh(); });
  }
  $("autoReload").addEventListener("change", (event) => { filter.auto = event.target.checked; writeHash(filter); });

  let resizeTimer = 0;
  window.addEventListener("resize", () => {
    clearTimeout(resizeTimer);
    resizeTimer = setTimeout(() => render(model, filter), CONFIG.RESIZE_DEBOUNCE_MS);
  });
  // data.js is a script, so a reload is the way to read a new export.
  setInterval(() => { if (filter.auto) location.reload(); }, CONFIG.RELOAD_PERIOD_MS);

  updateBadges(model);
  setText("footer", `Fuente: ${DATA.source || "tabla smartloft-data (DynamoDB)"} · ${model.items.length} ítems · `
    + `${model.byThing.size} placas · horas en hora local del navegador.`);
  refresh();
}

/** Loads data.js with a query that changes every time, so a reload never
 * gets a cached copy of an older export. */
function loadData() {
  const script = document.createElement("script");
  script.src = `${DATA_SCRIPT}?t=${Date.now()}`;
  script.onload = () => { DATA = window.SMARTLOFT_DATA || null; main(); };
  script.onerror = () => main();
  document.head.append(script);
}

loadData();
