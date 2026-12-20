#include <WiFi.h>
#include <WebServer.h>

const char* WIFI_SSID = "Your SSID";
const char* WIFI_PASS = "Your Password";

#define IN1 13
#define IN2 14
#define ENA 25

#define IN3 26
#define IN4 27
#define ENB 23

#define AUX_IN1 19
#define AUX_IN2 22

const int MAX_SPEED = 255;

bool armed = false;
bool auxOn = false;
int speedVal = 130;
WebServer server(80);

void stopCar() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

void forward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void backward() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}

void turnLeft() {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void turnRight() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
}

void setAux(bool on) {
  auxOn = on;
  digitalWrite(AUX_IN1, on ? HIGH : LOW);
  digitalWrite(AUX_IN2, LOW);
}

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 Car</title>
<style>
  body{font-family:sans-serif;text-align:center;margin:0;padding:16px;background:#111;color:#fff}
  .grid{display:grid;grid-template-columns:repeat(3,1fr);gap:12px;max-width:340px;margin:20px auto}
  button{padding:22px 0;font-size:18px;border:0;border-radius:12px;background:#2d7ff9;color:#fff}
  button:active{background:#1b57b5}
  .go{background:#22a559}.stop{background:#d93636}
</style></head><body>
<h2>ESP32 Car</h2>
<div class="grid">
  <button class="go" onclick="cmd('start')">Start</button>
  <button onclick="cmd('forward')">Forward</button>
  <button class="stop" onclick="cmd('stop')">Stop</button>
  <button onclick="cmd('left')">Left</button>
  <button class="stop" onclick="cmd('stop')">Stop</button>
  <button onclick="cmd('right')">Right</button>
  <span></span>
  <button onclick="cmd('backward')">Backward</button>
  <span></span>
</div>
<div class="grid">
  <button class="go" onclick="cmd('auxstart')">Extra ON</button>
  <span></span>
  <button class="stop" onclick="cmd('auxstop')">Extra OFF</button>
</div>
<p id="s"></p>
<p>Speed: <span id="sv">130</span></p>
<input type="range" min="60" max="255" value="130" style="width:80%"
  oninput="document.getElementById('sv').innerText=this.value; fetch('/speed?v='+this.value)">
<script>
function cmd(c){fetch('/'+c).then(r=>r.text()).then(t=>document.getElementById('s').innerText=t);}
</script></body></html>
)rawliteral";

void handleRoot()  { server.send_P(200, "text/html", PAGE); }
void handleStart() { armed = true;  server.send(200, "text/plain", "Armed - ready to drive"); }
void handleStop()  { armed = false; stopCar(); setAux(false); server.send(200, "text/plain", "Stopped"); }

void handleAuxStart() { setAux(true);  server.send(200, "text/plain", "Extra motors ON"); }
void handleAuxStop()  { setAux(false); server.send(200, "text/plain", "Extra motors OFF"); }

void handleSpeed() {
  if (server.hasArg("v")) {
    speedVal = constrain(server.arg("v").toInt(), 0, MAX_SPEED);
    ledcWrite(ENA, speedVal);
    ledcWrite(ENB, speedVal);
  }
  server.send(200, "text/plain", "Speed " + String(speedVal));
}

void drive(void (*fn)(), const char* msg) {
  if (!armed) { server.send(200, "text/plain", "Press Start first"); return; }
  fn();
  server.send(200, "text/plain", msg);
}

void setup() {
  Serial.begin(115200);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(AUX_IN1, OUTPUT);
  pinMode(AUX_IN2, OUTPUT);
  setAux(false);
  stopCar();

  ledcAttach(ENA, 1000, 8);
  ledcAttach(ENB, 1000, 8);
  ledcWrite(ENA, speedVal);
  ledcWrite(ENB, speedVal);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(500);

  int n = WiFi.scanNetworks();
  Serial.println("Networks found:");
  for (int i = 0; i < n; i++) {
    Serial.printf("  %s  (ch %d, %d dBm)\n", WiFi.SSID(i).c_str(), WiFi.channel(i), WiFi.RSSI(i));
  }

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting");
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 40) {
    delay(500); Serial.print("."); tries++;
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nFailed. Status code: " + String(WiFi.status()));
    ESP.restart();
  }
  Serial.println();
  Serial.print("Open in your browser: http://");
  Serial.println(WiFi.localIP());

  WiFi.setSleep(false);

  server.on("/", handleRoot);
  server.on("/start", handleStart);
  server.on("/stop", handleStop);
  server.on("/speed", handleSpeed);
  server.on("/auxstart", handleAuxStart);
  server.on("/auxstop",  handleAuxStop);
  server.on("/forward",  []() { drive(forward,   "Forward"); });
  server.on("/backward", []() { drive(backward,  "Backward"); });
  server.on("/left",     []() { drive(turnLeft,  "Left"); });
  server.on("/right",    []() { drive(turnRight, "Right"); });
  server.begin();
}

void loop() {
  server.handleClient();

  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 5000) {
    lastCheck = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi lost - stopping and reconnecting...");
      armed = false;
      stopCar();
      setAux(false);
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }
}