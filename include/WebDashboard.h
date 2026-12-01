#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <vector>
#include "Favicon.h"
#include "Config.h"
#include "DeviceStorage.h"
#include "DualRadioScheduler.h"
#include "MqttDiscovery.h"

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>868 MHz Dual-Mode Gateway</title>
<link rel="icon" href="/favicon.ico" type="image/x-icon">
<script>
if (localStorage.getItem('rf868-theme') === 'dark') document.documentElement.classList.add('dark-mode');
</script>
<style>
  :root {
    color-scheme: light;
    --page-bg: #f3f4f6;
    --surface: #fff;
    --text: #111827;
    --muted: #4b5563;
    --border: #d1d5db;
    --input-bg: #fff;
    --track-bg: #e5e7eb;
    --banner-bg: #fef3c7;
    --banner-border: #f59e0b;
    --banner-text: #92400e;
    --shadow: 0 1px 3px rgba(0,0,0,0.08);
  }
  :root.dark-mode {
    color-scheme: dark;
    --page-bg: #0f172a;
    --surface: #1e293b;
    --text: #e2e8f0;
    --muted: #a8b3c5;
    --border: #475569;
    --input-bg: #111c30;
    --track-bg: #334155;
    --banner-bg: #3c321b;
    --banner-border: #a16207;
    --banner-text: #fde68a;
    --shadow: 0 2px 8px rgba(0,0,0,0.28);
  }
  body { font-family: system-ui, sans-serif; background:var(--page-bg); color:var(--text); margin:0; padding:16px; transition:background-color .2s, color .2s; }
  .wrap { max-width:980px; margin:0 auto; }
  .card { background:var(--surface); color:var(--text); border-radius:10px; padding:16px; box-shadow:var(--shadow); margin-bottom:14px; }
  .grid { display:grid; grid-template-columns:repeat(auto-fill, minmax(290px, 1fr)); gap:14px; }
  .form-grid { display:grid; grid-template-columns:repeat(auto-fill, minmax(200px, 1fr)); gap:12px; }
  .badge { padding:4px 10px; border-radius:999px; color:#fff; font-weight:600; font-size:0.85rem; }
  .tabs { display:flex; gap:8px; margin-bottom:14px; }
  .tab-btn { padding:8px 16px; border-radius:8px; border:1px solid var(--border); background:var(--surface); color:var(--text); font-weight:600; cursor:pointer; }
  .tab-btn.active { background:#2563eb; color:#fff; border-color:#2563eb; }
  label { display:block; font-size:0.8rem; font-weight:600; color:var(--muted); margin-bottom:4px; }
  input, select { width:100%; box-sizing:border-box; padding:7px 9px; border:1px solid var(--border); border-radius:6px; background:var(--input-bg); color:var(--text); }
  button { padding:7px 12px; border-radius:6px; border:1px solid var(--border); background:var(--surface); color:var(--text); cursor:pointer; }
  button.primary { background:#2563eb; color:#fff; border:none; font-weight:600; }
  button.warn { background:#f59e0b; color:#fff; border:none; font-weight:600; }
  button.danger { background:#ef4444; color:#fff; border:none; }
  button.success { background:#10b981; color:#fff; border:none; }
  .banner { background:var(--banner-bg); color:var(--banner-text); border:1px solid var(--banner-border); border-radius:10px; padding:14px; margin-bottom:14px; }
  .header-actions { display:flex; align-items:center; gap:8px; }
  .theme-toggle { font-size:0.85rem; font-weight:600; }
  .last-heard { color:var(--muted); font-size:0.8rem; margin:-4px 0 10px; }
  .chart-label { display:flex; justify-content:space-between; color:var(--muted); font-size:0.75rem; margin:4px 0; }
  .sparkline { display:block; width:100%; height:42px; background:var(--input-bg); border-radius:5px; }
  .chart-empty { height:42px; display:flex; align-items:center; justify-content:center; background:var(--input-bg); border-radius:5px; color:var(--muted); font-size:0.75rem; }
  .status-meter { height:7px; background:var(--track-bg); border-radius:99px; overflow:hidden; }
  .status-meter > div { height:100%; border-radius:inherit; transition:width .3s; }
  :root.dark-mode .card [style*="color"] { color:var(--muted) !important; }
  :root.dark-mode .banner [style*="color"] { color:var(--banner-text) !important; }
  button:focus-visible, input:focus-visible, select:focus-visible { outline:2px solid #38bdf8; outline-offset:2px; }
</style>
</head>
<body>
<div class="wrap">
  <div class="card">
    <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px;">
      <h2 style="margin:0;">868 MHz Dual-Mode Gateway</h2>
      <div class="header-actions">
        <button id="theme-toggle" class="theme-toggle" type="button" aria-pressed="false" onclick="toggleTheme()">🌙 Dark</button>
        <span id="module-badge" class="badge" style="background:#6b7280;">RFM69: prüfe...</span>
        <span id="rf-badge" class="badge" style="background:#6b7280;">Lädt...</span>
      </div>
    </div>
    <div style="display:flex; height:10px; border-radius:6px; overflow:hidden; background:var(--track-bg); margin:12px 0 6px;">
      <div id="bar-ec" style="width:90%; background:#10b981;"></div>
      <div id="bar-lx" style="width:10%; background:#3b82f6;"></div>
    </div>
    <div style="display:flex; justify-content:space-between; font-size:0.85rem; color:#4b5563;">
      <span id="txt-ec">EC3000: --%</span>
      <span id="txt-ss">Smart-Switch: --</span>
      <span id="txt-lx">LaCrosse: --%</span>
    </div>
  </div>

  <!-- BANNER FÜR BATTERIEWECHSEL / NEUE ID BESTÄTIGEN -->
  <div id="batt-banner" class="banner" style="display:none;">
    <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px;">
      <div>
        <strong>Batteriewechsel aktiv für: <span id="batt-target-name"></span></strong>
        <div style="font-size:0.85rem; color:#92400e; margin-top:2px;">
          Jetzt neue Batterie einlegen – der Empfänger lauscht 30s exklusiv auf LaCrosse.
        </div>
      </div>
      <button onclick="cancelBatteryChange()">Abbrechen</button>
    </div>
    <div id="batt-candidates" style="margin-top:10px; display:flex; gap:8px; flex-wrap:wrap;"></div>
  </div>

  <div class="tabs">
    <button id="tab-dash" class="tab-btn active" onclick="showTab('dash')">Sensoren & Zähler</button>
    <button id="tab-cfg" class="tab-btn" onclick="showTab('cfg')">WLAN, MQTT & Pins</button>
  </div>

  <!-- TAB 1: DASHBOARD -->
  <div id="view-dash">
    <h3>LaCrosse Sensoren</h3>
    <div id="lx-list" class="grid"></div>

    <h3>EC3000 Energiezähler</h3>
    <div id="ec-list" class="grid"></div>
  </div>

  <!-- TAB 2: EINSTELLUNGEN -->
  <div id="view-cfg" style="display:none;">
    <form id="cfg-form" onsubmit="saveConfig(event)">
      <div class="card">
        <h3 style="margin-top:0;">WLAN-Verbindung</h3>
        <div class="form-grid">
          <div><label>WLAN SSID</label><input id="cfg-ssid" name="wifiSsid" placeholder="MeinWLAN"></div>
          <div><label>WLAN Passwort</label><input id="cfg-wpass" name="wifiPass" type="password" placeholder="Leer = unverändert"></div>
        </div>
      </div>

      <div class="card">
        <h3 style="margin-top:0;">MQTT & Home Assistant</h3>
        <div class="form-grid">
          <div><label>MQTT Broker IP / Host</label><input id="cfg-mhost" name="mqttHost" placeholder="192.168.178.10"></div>
          <div><label>MQTT Port</label><input id="cfg-mport" name="mqttPort" type="number" value="1883"></div>
          <div><label>MQTT Benutzer</label><input id="cfg-muser" name="mqttUser"></div>
          <div><label>MQTT Passwort</label><input id="cfg-mpass" name="mqttPass" type="password" placeholder="Leer = unverändert"></div>
          <div><label>Basis-Topic</label><input id="cfg-btopic" name="baseTopic" value="rf868-gateway"></div>
          <div><label>HA Discovery Prefix</label><input id="cfg-dpref" name="discoveryPrefix" value="homeassistant"></div>
        </div>
      </div>

      <div class="card">
        <h3 style="margin-top:0;">Funkzeit & Sensorfilter</h3>
        <div class="form-grid">
          <div><label>LaCrosse Airtime (Sekunden)</label><input name="lacrosseWindowSec" type="number" min="1" max="600" required></div>
          <div><label>EC3000 Airtime (Sekunden)</label><input name="ec3000WindowSec" type="number" min="1" max="600" required></div>
          <div>
            <label>Sensorfilter</label>
            <select id="cfg-filter-mode" name="sensorFilterMode">
              <option value="disabled">Aus</option>
              <option value="whitelist">Whitelist (nur gelistete IDs)</option>
              <option value="blacklist">Blacklist (gelistete IDs ignorieren)</option>
            </select>
          </div>
          <div><label>LaCrosse RF-IDs (dezimal, max. 63)</label><input id="cfg-lx-ids" name="lacrosseFilterIds" placeholder="z. B. 12, 27"></div>
          <div><label>EC3000 IDs (hexadezimal)</label><input id="cfg-ec-ids" name="ec3000FilterIds" placeholder="z. B. 1A2B, 00CD"></div>
          <div><label>OTA-Passwort ändern</label><input name="otaPassword" type="password" placeholder="Leer = unverändert"></div>
        </div>
        <div style="font-size:0.85rem;color:#6b7280;margin-top:8px;">
          Airtime: 1–600 Sekunden. Filter-ID-Listen durch Kommas trennen; eine leere Whitelist ignoriert alle Sensoren. Änderungen werden gespeichert und starten das Gateway neu.
        </div>
      </div>

      <div class="card">
        <h3 style="margin-top:0;">RFM69CW Hardware & SPI-Pins</h3>
        <div class="form-grid">
          <div>
            <label>LaCrosse Empfangsbandbreite</label>
            <select id="cfg-rxbw" name="rxBwReg">
              <option value="66">125 kHz (Standard)</option>
              <option value="73">200 kHz</option>
              <option value="65">250 kHz (Breit)</option>
            </select>
          </div>
          <div><label>GPIO SCK</label><input id="cfg-psck" name="pinSck" type="number"></div>
          <div><label>GPIO MISO</label><input id="cfg-pmiso" name="pinMiso" type="number"></div>
          <div><label>GPIO MOSI</label><input id="cfg-pmosi" name="pinMosi" type="number"></div>
          <div><label>GPIO NSS (CS)</label><input id="cfg-pnss" name="pinNss" type="number"></div>
          <div><label>GPIO RESET</label><input id="cfg-prst" name="pinReset" type="number"></div>
          <div><label>GPIO DIO0</label><input id="cfg-pdio0" name="pinDio0" type="number"></div>
        </div>
      </div>

      <div style="display:flex; gap:10px; align-items:center;">
        <button type="submit" class="primary">Einstellungen speichern & Neustarten</button>
        <span id="cfg-msg" style="font-size:0.9rem; color:#10b981; font-weight:600;"></span>
      </div>
    </form>

    <form id="ota-form" onsubmit="uploadFirmware(event)">
      <div class="card">
        <h3 style="margin-top:0;">Firmware-Update (OTA)</h3>
        <div class="form-grid">
          <div><label>OTA-Passwort</label><input id="ota-upload-pass" type="password" required placeholder="Standard: admin"></div>
          <div><label>Firmware-Datei (.bin)</label><input name="firmware" type="file" accept=".bin" required></div>
        </div>
        <div style="font-size:0.85rem;color:#6b7280;margin-top:8px;">
          Das OTA-Standardpasswort lautet admin; ändere es in den Einstellungen, bevor das Gateway in einem nicht vertrauenswürdigen Netzwerk erreichbar ist.
        </div>
        <div style="display:flex;gap:10px;align-items:center;margin-top:10px;">
          <button type="submit" class="warn">Firmware hochladen</button>
          <span id="ota-msg" style="font-size:0.9rem;"></span>
        </div>
      </div>
    </form>
  </div>
</div>

<script>
function esc(s){ return String(s).replace(/[&<>"']/g, m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m])); }

function formatLastHeard(seconds) {
  if (seconds === null || seconds === undefined) return 'Noch nie empfangen';
  if (seconds < 60) return `Zuletzt gehört: vor ${seconds} s`;
  if (seconds < 3600) return `Zuletzt gehört: vor ${Math.floor(seconds / 60)} min`;
  if (seconds < 86400) return `Zuletzt gehört: vor ${Math.floor(seconds / 3600)} h`;
  return `Zuletzt gehört: vor ${Math.floor(seconds / 86400)} d`;
}

function renderSparkline(history, color, label) {
  const values = (history || []).map(Number).filter(Number.isFinite);
  if (!values.length) return '<div class="chart-empty">Sammelt Messwerte …</div>';

  const min = Math.min(...values);
  const max = Math.max(...values);
  const range = max - min || 1;
  const points = values.map((value, index) => {
    const x = values.length === 1 ? 60 : index * 120 / (values.length - 1);
    const y = 34 - ((value - min) / range) * 26;
    return `${x},${y}`;
  }).join(' ');
  const mark = values.length === 1
    ? `<circle cx="60" cy="${34 - ((values[0] - min) / range) * 26}" r="3" fill="${color}"/>`
    : `<polyline points="${points}" fill="none" stroke="${color}" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"/>`;
  return `<svg class="sparkline" viewBox="0 0 120 42" preserveAspectRatio="none" role="img" aria-label="${label}">
    <line x1="0" y1="36" x2="120" y2="36" stroke="currentColor" opacity=".15"/>
    ${mark}
  </svg>`;
}

function renderTemperatureMeter(temperature) {
  if (temperature === null || !Number.isFinite(temperature)) return '';
  const pct = Math.max(0, Math.min(100, (temperature + 10) * 2));
  return `<div class="status-meter" title="Temperaturskala: -10 bis 40 °C"><div style="width:${pct}%;background:linear-gradient(90deg,#38bdf8,#f59e0b,#ef4444)"></div></div>
    <div class="chart-label"><span>Temperaturbereich</span><span>-10 bis 40 °C</span></div>`;
}

function renderPowerMeter(power, history) {
  const peak = Math.max(1, ...(history || []).map(Number).filter(Number.isFinite));
  const pct = Math.max(0, Math.min(100, power / peak * 100));
  return `<div class="status-meter" title="Leistung relativ zum Höchstwert im Verlauf"><div style="width:${pct}%;background:#10b981"></div></div>
    <div class="chart-label"><span>Relativ zum bisherigen Höchstwert</span><span>${peak.toFixed(1)} W</span></div>`;
}

function applyTheme(dark) {
  document.documentElement.classList.toggle('dark-mode', dark);
  const button = document.getElementById('theme-toggle');
  button.textContent = dark ? '☀️ Light' : '🌙 Dark';
  button.setAttribute('aria-pressed', String(dark));
}

function toggleTheme() {
  const dark = !document.documentElement.classList.contains('dark-mode');
  localStorage.setItem('rf868-theme', dark ? 'dark' : 'light');
  applyTheme(dark);
}

applyTheme(document.documentElement.classList.contains('dark-mode'));

function showTab(t) {
  document.getElementById('view-dash').style.display = (t === 'dash') ? 'block' : 'none';
  document.getElementById('view-cfg').style.display  = (t === 'cfg')  ? 'block' : 'none';
  document.getElementById('tab-dash').classList.toggle('active', t === 'dash');
  document.getElementById('tab-cfg').classList.toggle('active', t === 'cfg');
  if (t === 'cfg') loadConfig();
}

async function loadConfig() {
  const res = await fetch('/api/config');
  const c = await res.json();
  document.getElementById('cfg-ssid').value   = c.wifiSsid || '';
  document.getElementById('cfg-mhost').value  = c.mqttHost || '';
  document.getElementById('cfg-mport').value  = c.mqttPort || 1883;
  document.getElementById('cfg-muser').value  = c.mqttUser || '';
  document.getElementById('cfg-btopic').value = c.baseTopic || 'rf868-gateway';
  document.getElementById('cfg-dpref').value  = c.discoveryPrefix || 'homeassistant';
  document.querySelector('[name="lacrosseWindowSec"]').value = c.lacrosseWindowSec;
  document.querySelector('[name="ec3000WindowSec"]').value = c.ec3000WindowSec;
  document.getElementById('cfg-filter-mode').value = c.sensorFilterMode;
  document.getElementById('cfg-lx-ids').value = c.lacrosseFilterIds || '';
  document.getElementById('cfg-ec-ids').value = c.ec3000FilterIds || '';
  document.getElementById('cfg-rxbw').value   = String(c.rxBwReg || 66);
  document.getElementById('cfg-psck').value   = c.pinSck;
  document.getElementById('cfg-pmiso').value  = c.pinMiso;
  document.getElementById('cfg-pmosi').value  = c.pinMosi;
  document.getElementById('cfg-pnss').value   = c.pinNss;
  document.getElementById('cfg-prst').value   = c.pinReset;
  document.getElementById('cfg-pdio0').value  = c.pinDio0;
}

async function saveConfig(ev) {
  ev.preventDefault();
  const fd = new FormData(ev.target);
  const params = new URLSearchParams();
  for (const [k, v] of fd.entries()) params.append(k, v);
  const msg = document.getElementById('cfg-msg');
  msg.style.color = '#10b981';
  msg.textContent = 'Speichere & starte neu...';
  const res = await fetch('/api/config', { method: 'POST', body: params });
  if (!res.ok) {
    const result = await res.json();
    msg.style.color = '#ef4444';
    msg.textContent = result.error || 'Einstellungen konnten nicht gespeichert werden.';
    return;
  }
  setTimeout(() => { location.reload(); }, 4000);
}

async function uploadFirmware(ev) {
  ev.preventDefault();
  const form = ev.target;
  const password = document.getElementById('ota-upload-pass').value;
  const credentials = btoa(String.fromCharCode(...new TextEncoder().encode(`admin:${password}`)));
  const msg = document.getElementById('ota-msg');
  msg.textContent = 'Firmware wird hochgeladen...';
  const res = await fetch('/api/ota', {
    method: 'POST',
    headers: { Authorization: `Basic ${credentials}` },
    body: new FormData(form)
  });
  msg.textContent = await res.text();
  if (res.ok) msg.textContent += ' Das Gateway startet neu.';
}

async function poll() {
  if (document.getElementById('view-dash').style.display === 'none') return;
  const res = await fetch('/api/status');
  const d = await res.json();
  const rs = d.radio_scheduler;
  const moduleBadge = document.getElementById('module-badge');
  const module = d.rf_module;
  if (module && module.connected) {
    moduleBadge.textContent = `RFM69 OK (0x${module.version.toString(16).toUpperCase()})`;
    moduleBadge.style.background = '#10b981';
  } else {
    moduleBadge.textContent = 'RFM69: keine Antwort';
    moduleBadge.style.background = '#ef4444';
  }

  const b = document.getElementById('rf-badge');
  b.textContent = rs.locked ? `Discovery-Lock (${rs.remaining_s}s)` : `${rs.active_mode} (${rs.remaining_s}s)`;
  b.style.background = rs.locked ? '#f59e0b' : (rs.active_mode === 'EC3000' ? '#10b981' : '#3b82f6');
  document.getElementById('bar-ec').style.width = rs.ec3000_dwell_pct + '%';
  document.getElementById('bar-lx').style.width = rs.lacrosse_dwell_pct + '%';
  document.getElementById('txt-ec').textContent = `EC3000: ${rs.ec3000_dwell_pct}%`;
  document.getElementById('txt-lx').textContent = `LaCrosse: ${rs.lacrosse_dwell_pct}%`;
  document.getElementById('txt-ss').textContent = `Smart-Switches: ${rs.early_switches}/${rs.early_switches + rs.timeout_switches}`;

  const br = d.battery_replacement;
  const banner = document.getElementById('batt-banner');
  if (br && br.active) {
    banner.style.display = 'block';
    document.getElementById('batt-target-name').textContent = `${br.target_name} (Logisch ${br.target_logical_id})`;
    const candDiv = document.getElementById('batt-candidates');
    if (br.candidates && br.candidates.length > 0) {
      candDiv.innerHTML = br.candidates.map(c => `
        <button class="success" onclick="confirmReplacement(${c.rf_id})">
          Neue ID ${c.rf_id} (${c.temp.toFixed(1)} °C, ${c.rssi} dBm) übernehmen
        </button>`).join('');
    } else {
      candDiv.innerHTML = '<span style="font-size:0.85rem; color:#78350f;">Warte auf neues Funkpaket...</span>';
    }
  } else {
    banner.style.display = 'none';
  }

  if (!document.activeElement || document.activeElement.tagName !== 'INPUT') {
    document.getElementById('lx-list').innerHTML = (d.lacrosse_sensors || []).map(s => `
      <div class="card" style="border-left:4px solid ${s.enabled?'#3b82f6':'#9ca3af'}">
        <div style="display:flex;justify-content:space-between;font-size:0.85rem;color:#6b7280;">
          <span>RF-ID ${s.id} · Logisch ${s.logical_id} ${s.battery_low ? '⚠️ Batt' : ''}</span>
          <span>${s.rssi} dBm</span>
        </div>
        <div style="font-size:1.3rem;font-weight:bold;margin:8px 0;">
          ${s.temperature !== null ? s.temperature.toFixed(1)+' °C' : '--'} ${s.has_humidity ? '· '+s.humidity+' %' : ''}
        </div>
        ${renderTemperatureMeter(s.temperature)}
        <div class="chart-label"><span>Temperaturverlauf</span><span>${(s.history || []).length} / 24 Messungen</span></div>
        ${renderSparkline(s.history, '#3b82f6', 'Temperaturverlauf')}
        <div class="last-heard">${formatLastHeard(s.last_heard_seconds_ago)}</div>
        <div style="display:flex;gap:6px;margin-bottom:6px;">
          <input id="lx-n-${s.logical_id}" value="${esc(s.name)}" style="flex:1;">
          <button onclick="saveLx(${s.logical_id}, ${s.enabled})">OK</button>
          <button class="${s.enabled?'danger':'success'}" onclick="saveLx(${s.logical_id}, ${!s.enabled})">${s.enabled?'Aus':'An'}</button>
        </div>
        <button class="warn" style="width:100%;font-size:0.8rem;" onclick="startBatteryChange(${s.logical_id})">
          Batteriewechsel (30s Scan)
        </button>
      </div>`).join('');

    document.getElementById('ec-list').innerHTML = (d.ec3000_devices || []).map(e => `
      <div class="card" style="border-left:4px solid ${e.enabled?'#10b981':'#9ca3af'}">
        <div style="display:flex;justify-content:space-between;font-size:0.85rem;color:#6b7280;">
          <span>ID ${e.id}</span><span>${e.rssi} dBm</span>
        </div>
        <div style="font-size:1.3rem;font-weight:bold;margin:8px 0;">
          ${e.power.toFixed(1)} W · ${e.energy.toFixed(2)} kWh
        </div>
        ${renderPowerMeter(e.power, e.history)}
        <div class="chart-label"><span>Leistungsverlauf</span><span>${(e.history || []).length} / 24 Messungen</span></div>
        ${renderSparkline(e.history, '#10b981', 'Leistungsverlauf')}
        <div class="last-heard">${formatLastHeard(e.last_heard_seconds_ago)}</div>
        <div style="display:flex;gap:6px;">
          <input id="ec-n-${e.id}" value="${esc(e.name)}" style="flex:1;">
          <button onclick="saveEc('${e.id}', ${e.enabled})">OK</button>
          <button class="${e.enabled?'danger':'success'}" onclick="saveEc('${e.id}', ${!e.enabled})">${e.enabled?'Aus':'An'}</button>
        </div>
      </div>`).join('');
  }
}

async function startBatteryChange(logicalId) {
  await fetch('/api/lacrosse/battery-change', { method:'POST', body: new URLSearchParams({logical_id: logicalId}) });
  poll();
}
async function confirmReplacement(newRfId) {
  await fetch('/api/lacrosse/confirm-replacement', { method:'POST', body: new URLSearchParams({new_rf_id: newRfId}) });
  poll();
}
async function cancelBatteryChange() {
  await fetch('/api/lacrosse/cancel-battery-change', { method:'POST' });
  poll();
}

async function saveLx(id, en) {
  const name = document.getElementById('lx-n-' + id).value;
  await fetch('/api/lacrosse/update', { method:'POST', body: new URLSearchParams({id, name, enabled: en?'1':'0'}) });
  poll();
}
async function saveEc(id, en) {
  const name = document.getElementById('ec-n-' + id).value;
  await fetch('/api/ec3000/update', { method:'POST', body: new URLSearchParams({id, name, enabled: en?'1':'0'}) });
  poll();
}
setInterval(poll, 2000);
poll();
</script>
</body>
</html>
)rawliteral";

struct BatteryReplacementSession {
  bool active = false;
  uint8_t targetLogicalId = 0;
  uint8_t oldRfId = 0;
  uint32_t startedAtMs = 0;
  uint8_t knownRfIds[32] = {};

  void markKnown(uint8_t rfId) {
    knownRfIds[rfId >> 3] |= (1U << (rfId & 7));
  }

  bool wasKnown(uint8_t rfId) const {
    return knownRfIds[rfId >> 3] & (1U << (rfId & 7));
  }
};

static BatteryReplacementSession battSession;
static bool otaUpdateFinished = false;

inline void setupWebServerRoutes(WebServer& server, GatewayConfig& cfg, PubSubClient& mqtt,
                                 DualRadioScheduler& sched, RadioDiagnostics& diag,
                                 std::vector<LaCrosseSensor>& lxList, std::vector<EC3000Device>& ecList) {
  server.on("/", HTTP_GET, [&server]() {
    server.send_P(200, "text/html", INDEX_HTML);
  });

  server.on("/favicon.ico", HTTP_GET, [&server]() {
    server.sendHeader("Cache-Control", "public, max-age=86400");
    server.send_P(200, "image/x-icon", reinterpret_cast<const char*>(FAVICON_ICO), sizeof(FAVICON_ICO));
  });

  server.on("/api/ota", HTTP_POST,
    [&]() {
      if (!server.authenticate("admin", cfg.otaPassword.c_str())) {
        server.requestAuthentication();
        return;
      }
      if (Update.hasError()) {
        server.send(500, "text/plain", String("Firmware update failed: ") + Update.errorString());
        return;
      }
      if (!otaUpdateFinished) {
        server.send(400, "text/plain", "No completed firmware image was received.");
        return;
      }
      server.send(200, "text/plain", "Firmware upload complete.");
      delay(750);
      ESP.restart();
    },
    [&]() {
      if (!server.authenticate("admin", cfg.otaPassword.c_str())) return;
      HTTPUpload& upload = server.upload();
      if (upload.status == UPLOAD_FILE_START) {
        otaUpdateFinished = false;
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) Update.printError(Serial);
      } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) Update.printError(Serial);
      } else if (upload.status == UPLOAD_FILE_END) {
        otaUpdateFinished = Update.end(true);
        if (!otaUpdateFinished) Update.printError(Serial);
      } else if (upload.status == UPLOAD_FILE_ABORTED) {
        otaUpdateFinished = false;
        Update.abort();
      }
    });

  server.on("/api/lacrosse/battery-change", HTTP_POST, [&]() {
    uint8_t lid = (uint8_t)server.arg("logical_id").toInt();
    battSession = BatteryReplacementSession{};
    battSession.active = true;
    battSession.targetLogicalId = lid;
    battSession.startedAtMs = millis();

    for (const auto& s : lxList) {
      battSession.markKnown(s.rfId);
      if (s.logicalId == lid) battSession.oldRfId = s.rfId;
    }

    sched.lockLaCrosseForDiscovery(30000);
    server.send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/lacrosse/confirm-replacement", HTTP_POST, [&]() {
    if (!battSession.active) {
      server.send(400, "application/json", "{\"error\":\"no active session\"}");
      return;
    }
    uint8_t newRfId = (uint8_t)server.arg("new_rf_id").toInt();

    float lastTemp = NAN;
    uint8_t lastHum = 0;
    bool hasHum = true;
    int8_t lastRssi = -120;

    for (auto it = lxList.begin(); it != lxList.end(); ) {
      if (it->rfId == newRfId && it->logicalId != battSession.targetLogicalId) {
        lastTemp = it->temperature;
        lastHum = it->humidity;
        hasHum = it->hasHumidity;
        lastRssi = it->rssi;
        it = lxList.erase(it);
      } else {
        ++it;
      }
    }

    for (auto& s : lxList) {
      if (s.logicalId == battSession.targetLogicalId) {
        s.rfId = newRfId;
        if (cfg.sensorFilterMode == SensorFilterMode::FILTER_ALLOW_ONLY &&
            sensorIdListContains(cfg.lacrosseFilterIds, battSession.oldRfId, 10)) {
          cfg.lacrosseFilterIds = replaceSensorIdInList(
              cfg.lacrosseFilterIds, battSession.oldRfId, newRfId, 10);
          saveGatewayConfig(cfg);
        }
        s.batteryLow = false;
        s.newBattery = false;
        if (!isnan(lastTemp)) {
          s.temperature = lastTemp;
          s.humidity = lastHum;
          s.hasHumidity = hasHum;
          s.rssi = lastRssi;
          s.lastSeenMs = millis();
        }
        DeviceStorage::saveLaCrosseList(lxList);
        if (s.enabled && mqtt.connected()) {
          MqttDiscovery::publishLaCrosseState(mqtt, cfg, s);
        }
        break;
      }
    }

    battSession.active = false;
    sched.releaseLockAndResume();
    server.send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/lacrosse/cancel-battery-change", HTTP_POST, [&]() {
    battSession.active = false;
    sched.releaseLockAndResume();
    server.send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/config", HTTP_GET, [&]() {
    JsonDocument doc;
    doc["wifiSsid"] = cfg.wifiSsid;
    doc["mqttHost"] = cfg.mqttHost;
    doc["mqttPort"] = cfg.mqttPort;
    doc["mqttUser"] = cfg.mqttUser;
    doc["baseTopic"] = cfg.baseTopic;
    doc["discoveryPrefix"] = cfg.discoveryPrefix;
    doc["lacrosseWindowSec"] = cfg.lacrosseWindowMs / 1000;
    doc["ec3000WindowSec"] = cfg.ec3000WindowMs / 1000;
    doc["sensorFilterMode"] = cfg.sensorFilterMode == SensorFilterMode::FILTER_ALLOW_ONLY ? "whitelist"
                              : cfg.sensorFilterMode == SensorFilterMode::FILTER_DENY_LIST ? "blacklist" : "disabled";
    doc["lacrosseFilterIds"] = cfg.lacrosseFilterIds;
    doc["ec3000FilterIds"] = cfg.ec3000FilterIds;
    doc["rxBwReg"] = cfg.rxBwReg;
    doc["pinSck"] = cfg.pinSck;
    doc["pinMiso"] = cfg.pinMiso;
    doc["pinMosi"] = cfg.pinMosi;
    doc["pinNss"] = cfg.pinNss;
    doc["pinReset"] = cfg.pinReset;
    doc["pinDio0"] = cfg.pinDio0;
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
  });

  server.on("/api/config", HTTP_POST, [&]() {
    uint32_t lacrosseWindowMs = cfg.lacrosseWindowMs;
    uint32_t ec3000WindowMs = cfg.ec3000WindowMs;
    SensorFilterMode filterMode = cfg.sensorFilterMode;
    String lacrosseFilterIds = cfg.lacrosseFilterIds;
    String ec3000FilterIds = cfg.ec3000FilterIds;

    if (server.hasArg("lacrosseWindowSec")) {
      long seconds = server.arg("lacrosseWindowSec").toInt();
      if (seconds < 1 || seconds > 600) {
        server.send(400, "application/json", "{\"error\":\"LaCrosse airtime must be 1-600 seconds\"}");
        return;
      }
      lacrosseWindowMs = (uint32_t)seconds * 1000UL;
    }
    if (server.hasArg("ec3000WindowSec")) {
      long seconds = server.arg("ec3000WindowSec").toInt();
      if (seconds < 1 || seconds > 600) {
        server.send(400, "application/json", "{\"error\":\"EC3000 airtime must be 1-600 seconds\"}");
        return;
      }
      ec3000WindowMs = (uint32_t)seconds * 1000UL;
    }
    if (server.hasArg("sensorFilterMode")) {
      String mode = server.arg("sensorFilterMode");
      if (mode == "disabled") filterMode = SensorFilterMode::FILTER_NONE;
      else if (mode == "whitelist") filterMode = SensorFilterMode::FILTER_ALLOW_ONLY;
      else if (mode == "blacklist") filterMode = SensorFilterMode::FILTER_DENY_LIST;
      else {
        server.send(400, "application/json", "{\"error\":\"Invalid sensor filter mode\"}");
        return;
      }
    }
    if (server.hasArg("lacrosseFilterIds")) lacrosseFilterIds = server.arg("lacrosseFilterIds");
    if (server.hasArg("ec3000FilterIds")) ec3000FilterIds = server.arg("ec3000FilterIds");
    if (!validateSensorIdList(lacrosseFilterIds, 63, 10) ||
        !validateSensorIdList(ec3000FilterIds, 0xFFFF, 16)) {
      server.send(400, "application/json", "{\"error\":\"Invalid sensor ID list\"}");
      return;
    }

    if (server.hasArg("wifiSsid")) cfg.wifiSsid = server.arg("wifiSsid");
    if (server.hasArg("wifiPass") && server.arg("wifiPass").length() > 0) cfg.wifiPass = server.arg("wifiPass");
    if (server.hasArg("mqttHost")) cfg.mqttHost = server.arg("mqttHost");
    if (server.hasArg("mqttPort")) cfg.mqttPort = (uint16_t)server.arg("mqttPort").toInt();
    if (server.hasArg("mqttUser")) cfg.mqttUser = server.arg("mqttUser");
    if (server.hasArg("mqttPass") && server.arg("mqttPass").length() > 0) cfg.mqttPass = server.arg("mqttPass");
    if (server.hasArg("baseTopic")) cfg.baseTopic = server.arg("baseTopic");
    if (server.hasArg("discoveryPrefix")) cfg.discoveryPrefix = server.arg("discoveryPrefix");
    if (server.hasArg("otaPassword") && server.arg("otaPassword").length() > 0) cfg.otaPassword = server.arg("otaPassword");
    if (server.hasArg("rxBwReg")) cfg.rxBwReg = (uint8_t)server.arg("rxBwReg").toInt();
    if (server.hasArg("pinSck")) cfg.pinSck = (uint8_t)server.arg("pinSck").toInt();
    if (server.hasArg("pinMiso")) cfg.pinMiso = (uint8_t)server.arg("pinMiso").toInt();
    if (server.hasArg("pinMosi")) cfg.pinMosi = (uint8_t)server.arg("pinMosi").toInt();
    if (server.hasArg("pinNss")) cfg.pinNss = (uint8_t)server.arg("pinNss").toInt();
    if (server.hasArg("pinReset")) cfg.pinReset = (uint8_t)server.arg("pinReset").toInt();
    if (server.hasArg("pinDio0")) cfg.pinDio0 = (uint8_t)server.arg("pinDio0").toInt();
    cfg.lacrosseWindowMs = lacrosseWindowMs;
    cfg.ec3000WindowMs = ec3000WindowMs;
    cfg.sensorFilterMode = filterMode;
    cfg.lacrosseFilterIds = lacrosseFilterIds;
    cfg.ec3000FilterIds = ec3000FilterIds;

    saveGatewayConfig(cfg);
    server.send(200, "application/json", "{\"ok\":true}");
    delay(500);
    ESP.restart();
  });

  server.on("/api/status", HTTP_GET, [&]() {
    if (battSession.active && !sched.isLocked()) {
      battSession.active = false;
    }

    JsonDocument doc;
    JsonObject radioModule = doc["rf_module"].to<JsonObject>();
    radioModule["connected"] = diag.rfModuleConnected;
    if (diag.rfModuleConnected) radioModule["version"] = diag.rfModuleVersion;

    uint32_t elapsed = millis() - sched.modeStartMs;
    uint64_t lxMs = sched.totalLaCrosseMs + (sched.mode == RadioMode::LACROSSE ? elapsed : 0);
    uint64_t ecMs = sched.totalEC3000Ms + (sched.mode == RadioMode::EC3000 ? elapsed : 0);
    uint64_t tot = lxMs + ecMs;
    uint32_t winMax = sched.isLocked() ? (sched.lockUntilMs - sched.modeStartMs)
                     : (sched.mode == RadioMode::LACROSSE ? sched.maxLaCrosseWindowMs : sched.ec3000WindowMs);

    JsonObject rs = doc["radio_scheduler"].to<JsonObject>();
    rs["active_mode"] = (sched.mode == RadioMode::LACROSSE) ? "LaCrosse" : "EC3000";
    rs["locked"] = sched.isLocked();
    rs["remaining_s"] = elapsed < winMax ? (winMax - elapsed) / 1000 : 0;
    rs["lacrosse_dwell_pct"] = tot > 0 ? roundf((1000.0f * lxMs) / tot) / 10.0f : 0.0f;
    rs["ec3000_dwell_pct"] = tot > 0 ? roundf((1000.0f * ecMs) / tot) / 10.0f : 0.0f;
    rs["early_switches"] = sched.earlySwitchCount;
    rs["timeout_switches"] = sched.timeoutSwitchCount;

    JsonObject br = doc["battery_replacement"].to<JsonObject>();
    br["active"] = battSession.active;
    if (battSession.active) {
      br["target_logical_id"] = battSession.targetLogicalId;
      String tName = String(battSession.targetLogicalId);
      for (const auto& s : lxList) {
        if (s.logicalId == battSession.targetLogicalId && s.name.length() > 0) tName = s.name;
      }
      br["target_name"] = tName;

      JsonArray cands = br["candidates"].to<JsonArray>();
      for (const auto& s : lxList) {
        if (!battSession.wasKnown(s.rfId) && s.lastSeenMs >= battSession.startedAtMs && !isnan(s.temperature)) {
          JsonObject c = cands.add<JsonObject>();
          c["rf_id"] = s.rfId;
          c["temp"] = roundf(s.temperature * 10.0f) / 10.0f;
          c["rssi"] = s.rssi;
        }
      }
    }

    JsonArray lxArr = doc["lacrosse_sensors"].to<JsonArray>();
    for (const auto& s : lxList) {
      JsonObject o = lxArr.add<JsonObject>();
      o["id"] = s.rfId;
      o["logical_id"] = s.logicalId;
      o["name"] = s.name;
      o["enabled"] = s.enabled;
      o["has_humidity"] = s.hasHumidity;
      o["battery_low"] = s.batteryLow;
      if (!isnan(s.temperature)) o["temperature"] = roundf(s.temperature * 10.0f) / 10.0f;
      else o["temperature"] = nullptr;
      o["humidity"] = s.humidity;
      o["rssi"] = s.rssi;
      if (s.lastSeenMs == 0) o["last_heard_seconds_ago"] = nullptr;
      else o["last_heard_seconds_ago"] = (millis() - s.lastSeenMs) / 1000;
      JsonArray history = o["history"].to<JsonArray>();
      for (uint8_t i = 0; i < s.temperatureHistory.count; i++) {
        history.add(s.temperatureHistory.at(i));
      }
    }

    JsonArray ecArr = doc["ec3000_devices"].to<JsonArray>();
    for (const auto& e : ecList) {
      JsonObject o = ecArr.add<JsonObject>();
      char hexId[5];
      snprintf(hexId, sizeof(hexId), "%04X", e.id);
      o["id"] = hexId;
      o["name"] = e.name;
      o["enabled"] = e.enabled;
      o["power"] = e.powerW;
      o["energy"] = e.energyKwh;
      o["rssi"] = e.rssi;
      if (e.lastSeenMs == 0) o["last_heard_seconds_ago"] = nullptr;
      else o["last_heard_seconds_ago"] = (millis() - e.lastSeenMs) / 1000;
      JsonArray history = o["history"].to<JsonArray>();
      for (uint8_t i = 0; i < e.powerHistory.count; i++) {
        history.add(e.powerHistory.at(i));
      }
    }

    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
  });

  server.on("/api/lacrosse/update", HTTP_POST, [&]() {
    uint8_t lid = (uint8_t)server.arg("id").toInt();
    for (auto& s : lxList) {
      if (s.logicalId == lid) {
        bool wasEnabled = s.enabled;
        if (server.hasArg("name")) s.name = server.arg("name");
        if (server.hasArg("enabled")) s.enabled = (server.arg("enabled") == "1");
        DeviceStorage::saveLaCrosseList(lxList);
        if (mqtt.connected()) {
          if (s.enabled) {
            MqttDiscovery::publishLaCrosseDiscovery(mqtt, cfg, s);
            if (s.lastSeenMs != 0) MqttDiscovery::publishLaCrosseState(mqtt, cfg, s);
          } else if (wasEnabled) {
            MqttDiscovery::clearLaCrosseDiscovery(mqtt, cfg, s);
          }
        }
        break;
      }
    }
    server.send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/ec3000/update", HTTP_POST, [&]() {
    uint16_t eid = (uint16_t)strtol(server.arg("id").c_str(), nullptr, 16);
    for (auto& e : ecList) {
      if (e.id == eid) {
        bool wasEnabled = e.enabled;
        if (server.hasArg("name")) e.name = server.arg("name");
        if (server.hasArg("enabled")) e.enabled = (server.arg("enabled") == "1");
        DeviceStorage::saveEC3000List(ecList);
        if (mqtt.connected()) {
          if (e.enabled) {
            MqttDiscovery::publishEC3000Discovery(mqtt, cfg, e);
            if (e.lastSeenMs != 0) MqttDiscovery::publishEC3000State(mqtt, cfg, e);
          } else if (wasEnabled) {
            MqttDiscovery::clearEC3000Discovery(mqtt, cfg, e);
          }
        }
        break;
      }
    }
    server.send(200, "application/json", "{\"ok\":true}");
  });
}
