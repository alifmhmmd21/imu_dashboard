# ============================================================
#  app.py — Backend only
#  Flask + SocketIO + PySerial
#
#  Install:
#    pip install flask flask-socketio eventlet pyserial
#
#  Run:
#    python app.py
#
#  Then open browser:
#    http://localhost:5000
# ============================================================

import threading
import serial
import serial.tools.list_ports
from flask import Flask, render_template
from flask_socketio import SocketIO

# ── Config ────────────────────────────────────────────────────
SERIAL_PORT = "COM6"     # Change to your COM port
SERIAL_BAUD = 115200

# ── Flask + SocketIO ──────────────────────────────────────────
app = Flask(__name__)
app.config["SECRET_KEY"] = "imu-dashboard"
socketio = SocketIO(app, cors_allowed_origins="*", async_mode="threading")

# ── Serve frontend ────────────────────────────────────────────
@app.route("/")
def index():
    return render_template("index.html")

# ── Parse serial line ─────────────────────────────────────────
# Expected format from Heltec sender:
# Recv: R:5.49,P:15.77,Y:44.24,AX:-0.294,AY:0.104,AZ:0.998,GX:0.00,GY:0.12,GZ:0.00,T:38.8,N:660
def parse_line(line):
    try:
        if "Recv:" in line:
            line = line.split("Recv:")[1]

        parts = line.split(",")
        data  = {}

        for p in parts:
            if ":" not in p:
                continue
            key, val = p.split(":", 1)
            key = key.strip()
            val = val.strip()

            if   key == "R":  data["roll"]  = float(val)
            elif key == "P":  data["pitch"] = float(val)
            elif key == "Y":  data["yaw"]   = float(val)
            elif key == "AX": data["accX"]  = float(val)
            elif key == "AY": data["accY"]  = float(val)
            elif key == "AZ": data["accZ"]  = float(val)
            elif key == "GX": data["gyroX"] = float(val)
            elif key == "GY": data["gyroY"] = float(val)
            elif key == "GZ": data["gyroZ"] = float(val)
            elif key == "T":  data["temp"]  = float(val)
            elif key == "N":  data["seq"]   = int(float(val))

        return data if len(data) > 0 else None

    except Exception as e:
        print(f"[Parse error] {e}")
        return None

# ── Serial reader thread ──────────────────────────────────────
def serial_thread():
    print(f"[*] Opening serial port {SERIAL_PORT} at {SERIAL_BAUD} baud...")
    while True:
        try:
            ser = serial.Serial(SERIAL_PORT, SERIAL_BAUD, timeout=1)
            print(f"[OK] Serial port open — {SERIAL_PORT}")
            while True:
                raw = ser.readline().decode("utf-8", errors="ignore").strip()
                if not raw:
                    continue

                data = parse_line(raw)
                if data:
                    data["port"] = SERIAL_PORT
                    socketio.emit("imu", data)

        except serial.SerialException as e:
            print(f"[Serial error] {e} — retrying in 2s...")
            import time; time.sleep(2)
        except Exception as e:
            print(f"[Error] {e}")
            import time; time.sleep(2)

# ── Main ──────────────────────────────────────────────────────
if __name__ == "__main__":
    print("=" * 50)
    print("  IMU Dashboard — Flask + SocketIO")
    print("=" * 50)
    print(f"  Serial : {SERIAL_PORT} @ {SERIAL_BAUD} baud")
    print(f"  Open   : http://localhost:5000")
    print("=" * 50)

    ports = serial.tools.list_ports.comports()
    if ports:
        print("\n  Available COM ports:")
        for p in ports:
            print(f"    {p.device}  —  {p.description}")
    print()

    t = threading.Thread(target=serial_thread, daemon=True)
    t.start()

    socketio.run(app, host="0.0.0.0", port=5000, debug=False)
