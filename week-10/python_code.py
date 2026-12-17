import minimalmodbus
import serial
import time
import struct
import threading
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = '/dev/ttyUSB0'
SLAVE_ID = 1

state = {
    "connected": False,
    "limit_sw": 0,
    "accel_x": 0.0,
    "distance_cm": 0,
    "pump_on": False,
    "trigger_reason": "None",
    "manual_override": None,  # None = Auto, 1 = Force ON, 0 = Force OFF
    "status": "Waiting 2.5s for Arduino reset..."
}

HTML_PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>MCTA3203 Modbus RTU SCADA Monitor</title>
<style>
  body { font-family: system-ui, sans-serif; background: #0f172a; color: #f8fafc; margin: 0; padding: 24px; }
  .container { max-width: 840px; margin: auto; }
  header { display: flex; justify-content: space-between; align-items: center; margin-bottom: 20px; }
  .badge { padding: 6px 14px; border-radius: 999px; font-weight: 600; font-size: 13px; }
  .ok { background: #14532d; color: #4ade80; }
  .err { background: #7f1d1d; color: #fca5a5; }
  .grid { display: grid; grid-template-columns: repeat(2, 1fr); gap: 16px; }
  .card { background: #1e293b; border: 1px solid #334155; border-radius: 12px; padding: 20px; }
  .label { color: #94a3b8; font-size: 12px; text-transform: uppercase; letter-spacing: 0.06em; }
  .value { font-size: 34px; font-weight: 700; margin-top: 8px; }
  .sub { color: #64748b; font-size: 13px; margin-top: 6px; }
  .on { color: #4ade80; }
  .off { color: #94a3b8; }
  .controls { margin-top: 20px; display: flex; gap: 10px; flex-wrap: wrap; }
  button { padding: 10px 16px; border: none; border-radius: 8px; font-weight: 600; cursor: pointer; font-size: 14px; }
  .btn-auto { background: #3b82f6; color: white; }
  .btn-on { background: #22c55e; color: #052e16; }
  .btn-off { background: #ef4444; color: white; }
  .active-mode { outline: 3px solid #f8fafc; }
</style>
</head>
<body>
<div class="container">
  <header>
    <h2>MCTA3203 Modbus RTU Live Monitor</h2>
    <span id="connBadge" class="badge err">Connecting...</span>
  </header>

  <div class="grid">
    <div class="card">
      <div class="label">Limit Switch (Holding Reg 0)</div>
      <div id="swVal" class="value off">RELEASED (0)</div>
      <div class="sub">Trigger: Pressed (1)</div>
    </div>
    <div class="card">
      <div class="label">MPU6050 Accel X (Holding Reg 1)</div>
      <div id="accelVal" class="value">0.00 m/s²</div>
      <div class="sub">Trigger: Tilt |Accel X| &gt; 5.0 m/s²</div>
    </div>
    <div class="card">
      <div class="label">TF-Luna LiDAR (Holding Reg 2)</div>
      <div id="lidarVal" class="value">0 cm</div>
      <div class="sub">Trigger: Distance &lt; 15 cm</div>
    </div>
    <div class="card">
      <div class="label">Water Pump Relay (Holding Reg 3)</div>
      <div id="pumpVal" class="value off">OFF</div>
      <div id="reasonVal" class="sub">Active Trigger: None</div>
    </div>
  </div>

  <div class="controls">
    <button id="btnAuto" class="btn-auto active-mode" onclick="setMode('auto')">Auto Mode (All 3 Sensors)</button>
    <button id="btnOn" class="btn-on" onclick="setMode('on')">Force Pump ON</button>
    <button id="btnOff" class="btn-off" onclick="setMode('off')">Force Pump OFF</button>
  </div>
  <p id="statusMsg" style="color:#94a3b8; margin-top:14px; font-size:14px;"></p>
</div>

<script>
async function setMode(mode) {
  await fetch('/mode?set=' + mode);
  document.getElementById('btnAuto').classList.toggle('active-mode', mode === 'auto');
  document.getElementById('btnOn').classList.toggle('active-mode', mode === 'on');
  document.getElementById('btnOff').classList.toggle('active-mode', mode === 'off');
}

async function poll() {
  try {
    const res = await fetch('/data');
    const d = await res.json();

    const badge = document.getElementById('connBadge');
    badge.textContent = d.connected ? 'CONNECTED (/dev/ttyUSB0)' : 'RETRYING...';
    badge.className = 'badge ' + (d.connected ? 'ok' : 'err');

    const sw = document.getElementById('swVal');
    sw.textContent = d.limit_sw ? 'PRESSED (1)' : 'RELEASED (0)';
    sw.className = 'value ' + (d.limit_sw ? 'on' : 'off');

    const ax = document.getElementById('accelVal');
    ax.textContent = d.accel_x.toFixed(2) + ' m/s²';
    ax.className = 'value ' + (Math.abs(d.accel_x) > 5.0 ? 'on' : '');

    const ld = document.getElementById('lidarVal');
    ld.textContent = d.distance_cm + ' cm';
    ld.className = 'value ' + (d.distance_cm > 0 && d.distance_cm < 15 ? 'on' : '');

    const pump = document.getElementById('pumpVal');
    pump.textContent = d.pump_on ? 'ON' : 'OFF';
    pump.className = 'value ' + (d.pump_on ? 'on' : 'off');

    document.getElementById('reasonVal').textContent = 'Active Trigger: ' + d.trigger_reason;
    document.getElementById('statusMsg').textContent = 'Bus Status: ' + d.status;
  } catch (e) {}
}

setInterval(poll, 350);
poll();
</script>
</body>
</html>"""

def connect_slave():
    inst = minimalmodbus.Instrument(PORT, SLAVE_ID)
    inst.serial.baudrate = 9600
    inst.serial.bytesize = 8
    inst.serial.parity   = serial.PARITY_NONE
    inst.serial.stopbits = 1
    inst.serial.timeout  = 1.0
    inst.clear_buffers_before_each_transaction = True
    return inst

def modbus_loop():
    inst = connect_slave()
    time.sleep(2.5)

    while True:
        try:
            regs = inst.read_registers(0, 4, functioncode=3)
            limit_sw = regs[0]
            accel_x = struct.unpack('h', struct.pack('H', regs[1]))[0] / 100.0
            dist = regs[2]

            reasons = []
            if limit_sw == 1:
                reasons.append("Limit Switch")
            if 0 < dist < 15:
                reasons.append("LiDAR (<15cm)")
            if abs(accel_x) > 5.0:
                reasons.append("MPU6050 Tilt")

            if state["manual_override"] is not None:
                pump_cmd = state["manual_override"]
                reason_text = "Manual Override"
            else:
                pump_cmd = 1 if len(reasons) > 0 else 0
                reason_text = ", ".join(reasons) if reasons else "None"

            # Keep Register 3 continuously synced on every cycle
            time.sleep(0.05)
            inst.write_register(3, pump_cmd, functioncode=6)

            state.update({
                "connected": True,
                "limit_sw": limit_sw,
                "accel_x": accel_x,
                "distance_cm": dist,
                "pump_on": bool(pump_cmd),
                "trigger_reason": reason_text,
                "status": "Polling Slave ID 1 @ 9600 baud (FC 03 + FC 06)"
            })

        except (minimalmodbus.NoResponseError, minimalmodbus.InvalidResponseError) as e:
            state["connected"] = False
            state["status"] = f"Retrying ({type(e).__name__})..."

        except serial.SerialException:
            state["connected"] = False
            state["status"] = "USB serial glitch — reconnecting..."
            time.sleep(1.5)
            try:
                inst = connect_slave()
                time.sleep(2.0)
            except Exception:
                pass

        time.sleep(0.45)

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/data':
            body = json.dumps(state).encode()
            self.send_response(200)
            self.send_header('Content-Type', 'application/json')
            self.end_headers()
            self.wfile.write(body)
        elif self.path.startswith('/mode'):
            if 'set=on' in self.path:
                state["manual_override"] = 1
            elif 'set=off' in self.path:
                state["manual_override"] = 0
            else:
                state["manual_override"] = None
            self.send_response(200)
            self.end_headers()
        else:
            self.send_response(200)
            self.send_header('Content-Type', 'text/html')
            self.end_headers()
            self.wfile.write(HTML_PAGE.encode())

    def log_message(self, format, *args):
        pass

threading.Thread(target=modbus_loop, daemon=True).start()
print("Modbus Web Master running! Open http://127.0.0.1:5000 in Chromium.")
ThreadingHTTPServer(('0.0.0.0', 5000), Handler).serve_forever()
