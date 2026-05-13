/* ============================================================
   dashboard.js — IMU Dashboard frontend logic
   Connects to Flask-SocketIO, updates DOM with live IMU data
   ============================================================ */

const socket = io();
let packetCount = 0;
let rateCount   = 0;

// ── Hz counter (resets every second) ─────────────────────────
setInterval(() => {
  document.getElementById('rate').textContent = rateCount;
  rateCount = 0;
}, 1000);

// ── Helpers ───────────────────────────────────────────────────
function fmt(val, decimals = 2) {
  return (val >= 0 ? ' ' : '') + val.toFixed(decimals);
}

function setVal(id, val, decimals = 2) {
  const el = document.getElementById(id);
  if (el) el.textContent = fmt(val, decimals);
}

// Maps val in range [-range, +range] to bar width 0–100%
function setBar(id, val, range) {
  const pct = Math.min(100, Math.max(0, ((val + range) / (2 * range)) * 100));
  const el = document.getElementById(id);
  if (el) el.style.width = pct + '%';
}

// ── Socket events ─────────────────────────────────────────────
socket.on('connect', () => {
  document.getElementById('dot').classList.add('connected');
  document.getElementById('status-text').textContent = 'CONNECTED';
});

socket.on('disconnect', () => {
  document.getElementById('dot').classList.remove('connected');
  document.getElementById('status-text').textContent = 'DISCONNECTED';
});

socket.on('imu', (d) => {
  packetCount++;
  rateCount++;

  // Orientation
  if (d.roll  !== undefined) { setVal('roll',  d.roll);  setBar('bar-roll',  d.roll,  180); }
  if (d.pitch !== undefined) { setVal('pitch', d.pitch); setBar('bar-pitch', d.pitch, 180); }
  if (d.yaw   !== undefined) { setVal('yaw',   d.yaw);   setBar('bar-yaw',   d.yaw,   180); }

  // Accelerometer
  if (d.accX !== undefined) setVal('accX', d.accX, 3);
  if (d.accY !== undefined) setVal('accY', d.accY, 3);
  if (d.accZ !== undefined) setVal('accZ', d.accZ, 3);

  // Gyroscope
  if (d.gyroX !== undefined) setVal('gyroX', d.gyroX, 1);
  if (d.gyroY !== undefined) setVal('gyroY', d.gyroY, 1);
  if (d.gyroZ !== undefined) setVal('gyroZ', d.gyroZ, 1);

  // Stats
  if (d.temp !== undefined)
    document.getElementById('temp').textContent = d.temp.toFixed(1);

  if (d.seq !== undefined)
    document.getElementById('seq').textContent = d.seq;

  if (d.port !== undefined)
    document.getElementById('port-info').textContent = d.port;

  document.getElementById('packets').textContent = packetCount;
  document.getElementById('last-update').textContent =
    new Date().toLocaleTimeString();
});
