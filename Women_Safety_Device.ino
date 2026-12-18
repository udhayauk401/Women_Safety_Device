/*
  WOMEN SAFETY DEVICE - PHASE 2: Wi-Fi dashboard (AP mode) - v6 (MAX30100)
  ESP32 + SIM900A + NEO-6M GPS + MPU6050 + MAX30100 + Ai-Thinker VC-02 voice module
  v6: heart rate + SpO2 from a MAX30100 (green board: VIN SCL SDA INT IRD RD GND).
      No heart-rate library is needed: the sketch talks to the MAX30100 directly
      over I2C, sets the LED brightness to suit the finger by itself, and keeps
      measuring even when the dashboard or the SIM900A holds the ESP32 up.
      (v5 was the same sketch for the MAX30102.)
  v4: the GPS is found by itself: the ESP32 listens on GPIO4 and GPIO5 at the
      usual speeds, so it works even with the GPS TX/RX wires swapped, and the
      Serial Monitor says on which pin the data arrives.
  v3: GSM part set up for the SIM900A: longer start-up, baud rate fixed at
      9600, 3.3 V TTL pins, and it notices when the SIM900A restarts or
      warns that its supply voltage is too low.
  v2: the voice alert needs the TCK pin LOW first, then HIGH. A pin that is
      HIGH at power-on, or a short blip from the wake word, never sends an alert.
  ------------------------------------------------------------------------
  DASHBOARD (new in phase 2)
    The ESP32 makes its own Wi-Fi network (AP_SSID / AP_PASSWORD below).
    Connect a phone to it and open  http://192.168.4.1
    (many phones also show a "Sign in to network" notice that opens it).
    It refreshes every second: alert state, heart rate + SpO2, GPS location
    with an "Open in Google Maps" button, posture + angles, voice module,
    GSM signal, last SMS and the 10 most recent events.
    Buttons: SAVE ME, STOP, Send location (tap twice to confirm; they send real SMS).
    The phone needs mobile data only for the Google Maps button.

  VOICE ALERT (VC-02: say the wake word, e.g. "hello mei", then a command)
    1. After power-on the TCK pin must sit LOW for VOICE_LOW_ARM_MS; then the
       Serial Monitor shows "voice alert READY". Until then a HIGH pin is
       ignored, so the voice module starting up never sends an alert.
    2. "HELP ME" / "EMERGENCY" -> TCK goes LOW -> HIGH -> EMERGENCY:
       texts VOICE_ALERT_MESSAGE + heart rate + location to PHONE_NUMBER,
       then a location update every EMERGENCY_REPEAT_MIN minutes.
       The pin must stay HIGH for VOICE_HIGH_MS; shorter blips are ignored.
    3. "STOP" -> TCK goes LOW -> emergency ends, and (if SEND_STOP_SMS)
       texts VOICE_STOP_MESSAGE + location. The next "HELP ME" alerts again.
    If the pin is HIGH at power-on and stays HIGH, say "STOP" once.

  ALSO TEXTS a message + heart rate + latitude/longitude + Google Maps link:
    - once, as soon as the GPS gets its first fix after power-on
    - whenever you press the BOOT button on the ESP32 board
    - when PHONE_NUMBER texts LOCATION to the SIM900A's number
    - every SEND_EVERY_MINUTES minutes, if you set it above 0
    - when the MPU6050 detects:
        IMPACT: a knock harder than IMPACT_G (hit, hard fall)
        TILT:   tipped more than TILT_DEG from its start-up position
                for TILT_SECONDS (fallen over)
      At most one MPU6050 alert SMS every ALERT_COOLDOWN_S seconds.
  Each SMS is charged at your SIM's normal rate.

  SERIAL MONITOR (115200 baud, line ending "Newline")
    A status block prints every STATUS_PRINT_MS. Events print as they happen.
    Commands:
      sms     send the location SMS now
      saveme  test the emergency without speaking (sends a real SMS)
      stop    end the emergency (sends the "stopped" SMS)
      status  print the status block now
      pause   stop / restart the status block
      AT...   anything else goes straight to the SIM900A

  START-UP: power it on in its normal position and keep it still for the
  first couple of seconds. That position counts as "upright", and the gyro
  calibrates itself during that time.

  HEART RATE: rest a fingertip lightly on the MAX30100 and keep it still
  (pressing hard squeezes the blood out). The first heart rate and SpO2 take
  about 6-8 s. While the finger moves it shows "measuring".
  Hobby-module readings are rough, not medical-grade.
  The status block shows the sensor's IR level: with no finger it should stay
  well below FINGER_IR (7000), with a finger well above it.

  LIBRARIES (Arduino IDE: Tools > Manage Libraries)
    "TinyGPSPlus" by Mikal Hart
    WiFi, WebServer, DNSServer and Wire come with the ESP32 board package.
    The MAX30100 needs no library. The SparkFun MAX3010x library used by v5
    is not needed any more (it can't drive a MAX30100); it may stay installed.

  WIRING (v6: MAX30100 on the MAX30102's pins; v3: SIM900A; v2: + one resistor)
    SIM900A GSM board                    NEO-6M GPS (GY-NEO6MV2 board)
      5V/VCC -> 5 V 2 A supply (+)         VCC -> ESP32 VIN (5 V)
      GND    -> supply (-) and ESP32 GND   GND -> ESP32 GND
      3VT    -> ESP32 GPIO16 (its TX)      TX  -> ESP32 GPIO4 (GPS data comes in here)
      3VR    -> ESP32 GPIO17 (its RX)      RX  -> ESP32 GPIO5 (optional, not used)
      Use the 3.3 V TTL pins 3VT/3VR. Never wire 5VT to the ESP32 (5 V).
      Board with only TXD/RXD: TXD -> GPIO16, RXD -> GPIO17 (if its TXD
      is 5 V, feed it to GPIO16 through a 1k + 2k divider).
      No LEDs after power-on? Hold the board's PWR key for about 2 s.
      Network LED: blinks about every 1 s = searching, every 3 s = on the network.
    NEO-6M: the board has its own 3.3 V regulator, so VCC takes 3.3-5 V; VIN (5 V)
      is the steadier choice. Its TX pin gives 3.3 V, safe for the ESP32.
      Data flows as soon as it has power. Its LED blinks only once it has a fix,
      which needs open sky: the first fix can take 1-15 minutes.
    MPU6050 (I2C bus 1)                  MAX30100 (I2C bus 2, its own pins)
      VCC -> ESP32 3V3                     VIN -> ESP32 3V3
      GND -> ESP32 GND                     GND -> ESP32 GND
      SDA -> ESP32 GPIO21                  SDA -> ESP32 GPIO32
      SCL -> ESP32 GPIO22                  SCL -> ESP32 GPIO33
                                           INT, IRD, RD -> leave unconnected
                                           (still on GPIO21/22? it is found there too)
      The green MAX30100 board pulls SDA and SCL up to only 1.8 V. The ESP32 often
      copes with that, but if the Serial Monitor says "MAX30100: NOT FOUND" although
      the wiring is right: remove the board's three 4.7k resistors (marked 472) and
      fit one 4.7k resistor from SDA to 3V3 and one from SCL to 3V3.
      At start-up the Serial Monitor says on which pins each sensor answered.
    VC-02 voice module (Kit board)
      TCK -> ESP32 GPIO27  (3.3 V signal: HIGH = "HELP ME"/"EMERGENCY", LOW = "STOP")
      10 kOhm resistor from GPIO27 to GND (recommended: holds the pin LOW while
             the VC-02 starts up; TCK is the VC-02's debug clock pin)
      GND -> ESP32 GND     (must be shared, or the ESP32 can't read the pin)
      5V  -> 5 V supply (+)
*/

#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <TinyGPS++.h>
// The MAX30100 needs no library: its code is in the "MAX30100" section further down.

// ========================= EDIT THESE =========================
const char PHONE_NUMBER[] = "+919087888690";                  // concerned member who gets the SMS
const char SMS_MESSAGE[]  = "Location from my ESP32 tracker"; // keep under 50 characters
const unsigned long SEND_EVERY_MINUTES = 0;                    // 0 = off, e.g. 30 = every 30 min

// Dashboard Wi-Fi (the phone connects to this network)
const char AP_SSID[]     = "SafetyDevice";                    // Wi-Fi name
const char AP_PASSWORD[] = "safety123";                       // at least 8 characters

// Voice alert
const char VOICE_ALERT_MESSAGE[] = "EMERGENCY! Help needed (voice alert)";   // under 50 characters
const char VOICE_STOP_MESSAGE[]  = "Alert stopped (voice STOP)";             // under 50 characters
const unsigned long EMERGENCY_REPEAT_MIN = 2;   // location update every N min while active (0 = off)
const bool SEND_STOP_SMS = true;                // text PHONE_NUMBER when "STOP" ends the alert
const unsigned long VOICE_LOW_ARM_MS = 2000;    // after power-on the pin must be LOW this long first
const unsigned long VOICE_HIGH_MS    = 1000;    // then it must stay HIGH this long to start an alert

// MPU6050 alerts
const float IMPACT_G = 3.0;                 // knock that counts as a hit or fall (1.0 = gravity)
const float TILT_DEG = 60;                  // tilt that counts as fallen over
const unsigned long TILT_SECONDS     = 3;   // ...if it stays tilted this long
const unsigned long ALERT_COOLDOWN_S = 60;  // minimum gap between MPU6050 alert SMS

const unsigned long STATUS_PRINT_MS  = 2000;// how often the status block prints (0 = never)
// ==============================================================

const int BUTTON_PIN = 0;            // the BOOT button on the ESP32 board
const int SDA_PIN = 21;              // I2C bus 1 (Wire):  MPU6050 SDA
const int SCL_PIN = 22;              // I2C bus 1 (Wire):  MPU6050 SCL
const int HEART_SDA_PIN = 32;        // I2C bus 2 (Wire1): MAX30100 SDA
const int HEART_SCL_PIN = 33;        // I2C bus 2 (Wire1): MAX30100 SCL
const int VOICE_PIN = 27;            // from the VC-02 TCK pin
const int GPS_DATA_PIN     = 4;      // connect the GPS's TX pin here
const int GPS_DATA_PIN_ALT = 5;      // checked too, in case the GPS TX/RX wires are swapped
const unsigned long VOICE_DEBOUNCE_MS = 200;   // the pin must stay LOW this long to count as "STOP"
const unsigned long VOICE_BOOT_MS     = 5000;  // ignore the pin while the modules boot

HardwareSerial gsm(2);               // SIM900A: RX = GPIO16, TX = GPIO17
HardwareSerial gpsSerial(1);         // GPS data in on GPIO4 (or GPIO5, found by itself)
TinyGPSPlus gps;

bool moduleReady  = false;           // SIM900A answered and is on the network
bool sentFirstFix = false;           // first-fix SMS already sent
bool loggedFix    = false;           // "GPS fix found" event already logged

// GPS connection, found by itself: the pin that the GPS TX is on, and its speed
const long GPS_BAUDS[] = {9600, 4800, 38400, 57600, 115200};  // 9600 = NEO-6M default
const int  GPS_TRIES   = 10;          // 2 pins x 5 speeds
bool gpsFound       = false;          // valid GPS sentences are coming in
bool gpsStarted     = false;          // the GPS serial port has been started
bool gpsWarned      = false;          // "no data on any pin" printed for this search
int  gpsTry         = 0;              // pin/speed being tried now (0 = GPIO4 at 9600)
int  gpsPin         = GPS_DATA_PIN;   // pin being listened to
long gpsBaud        = 9600;           // speed being used
unsigned long gpsTryStart = 0;        // when this pin/speed was started
unsigned long gpsLastGood = 0;        // when the last valid sentence arrived
uint32_t gpsGoodAtStart   = 0;        // valid sentences counted before this try
uint32_t gpsGoodCount     = 0;        // valid sentences counted so far
bool lastButton   = HIGH;
unsigned long nextFirstFixTry = 0;
unsigned long lastTimedSend   = 0;
unsigned long lastStatus      = 0;
bool          statusPaused    = false;
int           gsmSignal       = -1;  // 0-31, 99 = unknown, -1 = not read yet
unsigned long lastGsmCheck    = 0;
unsigned long lastVoltageWarn = 0;  // last SIM900A supply-voltage warning
unsigned long lastInitTry     = 0;

// Last SMS, for the status block and the dashboard
unsigned long lastSmsTime   = 0;
bool          lastSmsOk     = false;
String        lastSmsReason = "";

// Voice emergency state
bool voiceArmed       = false;       // true once the pin has been LOW long enough after power-on
bool voiceRaw         = false;       // pin level right now
unsigned long voiceChangedAt = 0;    // when the pin last changed level
bool voicePinHigh     = false;       // accepted HIGH: "HELP ME" / "EMERGENCY" heard
bool voiceHighNoted   = false;       // "HIGH at start-up" message already printed
unsigned int  voiceBlips    = 0;     // short HIGH blips ignored since the last report
unsigned long voiceBlipMax  = 0;     // the longest of them, in ms
unsigned long voiceBlipNote = 0;     // when blips were last reported
bool emergencyActive  = false;
bool pendingEmergency = false;       // emergency SMS still to send
bool pendingStop      = false;       // "stopped" SMS still to send
String emergencySource = "";
unsigned long emergencySince      = 0;
unsigned long emergencyRetryAt    = 0;
unsigned long stopRetryAt         = 0;
unsigned long lastEmergencyUpdate = 0;

// MPU6050 state
uint8_t mpuAddr  = 0x68;
bool    mpuReady = false;
float restX = 0, restY = 0, restZ = 1;      // "upright" gravity direction (from start-up)
float fx = 0, fy = 0, fz = 1;               // smoothed gravity direction now, in g
float lastG = 1, peakG = 0, tiltNow = 0;    // for the status block
unsigned long lastMotionRead  = 0;
unsigned long tiltSince       = 0;          // when the current tilt began (0 = upright)
bool          tiltAlerted     = false;
unsigned long alertsAllowedAt = 0;          // end of the alert cooldown
unsigned long alertRetryAt    = 0;
String        alertText       = "";         // MPU6050 alert waiting to be sent ("" = none)

// MPU6050 angles (kept as -180..180 inside, shown as 0..360)
float gyroOffX = 0, gyroOffY = 0, gyroOffZ = 0;   // gyro zero, measured at start-up
float angleX = 0, angleY = 0, angleZ = 0;
unsigned long lastAngleMicros = 0;

// MAX30100 heart rate and SpO2 state (no library: the sketch talks to the MAX30100 directly)
const uint8_t HRM_ADDR        = 0x57;  // I2C address of the MAX30100
const uint8_t HRM_FIFO_WR_PTR = 0x02;  // FIFO write pointer: where the next reading goes
const uint8_t HRM_FIFO_OVF    = 0x03;  // FIFO overflow counter: readings lost while it was full
const uint8_t HRM_FIFO_RD_PTR = 0x04;  // FIFO read pointer: the next reading to read
const uint8_t HRM_FIFO_DATA   = 0x05;  // 4 bytes per reading: IR high, IR low, red high, red low
const uint8_t HRM_MODE        = 0x06;  // 0x40 = reset, 0x03 = SpO2 mode (red + IR LEDs on)
const uint8_t HRM_SPO2_CFG    = 0x07;  // resolution, readings per second, LED pulse length
const uint8_t HRM_LED_CFG     = 0x09;  // red LED current (high 4 bits), IR LED current (low 4 bits)
const uint8_t HRM_PART_ID     = 0xFF;  // 0x11 on a MAX30100 (0x15 on a MAX30102)
const float LED_MA[16] = {0, 4.4, 7.6, 11.0, 14.2, 17.4, 20.8, 24.0,       // LED current for
                          27.1, 30.6, 33.8, 37.0, 40.2, 43.6, 46.8, 50.0}; // each step, in mA
const uint8_t  HEART_LED_START  = 8;     // LED step while waiting for a finger (27.1 mA)
const uint16_t FINGER_IR        = 7000;  // IR level that means a finger is on (at 27.1 mA)
const uint16_t HEART_LIGHT_LOW  = 16000; // with a finger on, the LED currents are set to keep
const uint16_t HEART_LIGHT_HIGH = 52000; //   the light level between these (readings max 65535)

TwoWire *heartBus = &Wire1;           // the I2C bus the MAX30100 answered on
uint8_t heartOtherId = 0;             // part ID of a different sensor found at 0x57 (0 = none)
bool heartReady   = false;            // MAX30100 found and sending readings
bool heartStarted = false;            // initHeart() has run
bool fingerOn     = false;
unsigned long lastHeartCheck  = 0;
unsigned long lastHeartSample = 0;    // when readings last came in
unsigned long heartRetryAt    = 0;    // last search for a missing MAX30100
byte     heartErrors = 0;             // I2C errors in a row
uint8_t  irLed  = HEART_LED_START;    // LED current steps now (1-15)
uint8_t  redLed = HEART_LED_START;
float    irLevel = 0;                 // IR level, smoothed: finger on or off
uint32_t heartCount  = 0;             // readings handled so far: the clock for heartbeats
uint32_t settleUntil = 0;             // ignore readings until this one (finger placed, LEDs changed)
uint32_t learnUntil  = 0;             // after a finger is placed: learn the beat size until this one
float    heartHz = 100;               // the MAX30100's real readings per second (measured)
unsigned long heartHzSince = 0;       // start of the current rate measurement (0 = start again)
uint32_t heartHzCount = 0;            // heartCount at that start

// LED brightness control: light level added up over 25 readings (a quarter of a second)
uint32_t gainIrSum = 0, gainRedSum = 0;
byte     gainCount = 0;
bool     gainIrFull = false, gainRedFull = false;   // a reading hit the top of the range

// Pulse signal: light level minus its slow part (DC), with the noise smoothed out
float irDC = 0, redDC = 0;
float irF1 = 0, irF2 = 0, redF1 = 0, redF2 = 0;
float irSlow = 0, lastBeatSig = 0;    // for finding beats: slow drifts (breathing) taken out once more

// Heartbeats: found from the quick rise of the pulse at each beat (a "slope sum": the
// rising steps of the last 0.12 s added up), which slow drifts from breathing don't fool
const byte SLOPE_LEN = 12;            // 12 readings = 0.12 s, about how long a beat's rise lasts
float irHist[SLOPE_LEN], redHist[SLOPE_LEN];   // IR and red pulse over the last 0.12 s
float stepHist[SLOPE_LEN];            // rising steps of the IR pulse over the last 0.12 s
byte  histSpot = 0;
byte     beatState  = 0;              // 0 = waiting for a beat, 1 = rising, 2 = settling down
float    pulseTop   = 0;              // biggest slope sum of the beat being followed
uint32_t pulseTopAt = 0;
float    topIrRise = 0, topRedRise = 0;   // how much IR and red rose, at that moment
float    pulseSize  = 0;              // usual slope sum of a beat: over half of it counts
uint32_t lastBeatAt = 0;              // reading number of the last heartbeat (0 = none yet)
bool     beatGap    = false;          // readings were skipped: don't time the next beat
const byte RATE_SIZE = 4;             // beats averaged for the heart rate
uint16_t beatIntervals[RATE_SIZE];    // time between heartbeats, in readings
byte rateSpot = 0, rateCount = 0;
float beatAvg = 0;                    // usual time between heartbeats, in readings (0 = not known)
int  bpm = 0;                         // 0 = no reading yet
unsigned long bpmTime = 0;

// SpO2: how much the red light pulses compared with the IR light, over the last 4 beats
const byte SPO2_BEATS = 4;
float spo2Ir[SPO2_BEATS], spo2Red[SPO2_BEATS];   // each beat's rise, as a share of the light level
byte  spo2Spot = 0, spo2Filled = 0;
int   spo2 = 0;                       // 0 = no reading yet
unsigned long spo2Time = 0;

// Dashboard
WebServer server(80);
DNSServer dnsServer;
bool  webReady      = false;
bool  webSmsRequest = false;         // "Send location" pressed on the dashboard
float webPeakG      = 0;             // strongest knock since the dashboard last asked
int   lastPhones    = 0;
unsigned long lastPhoneCheck = 0;

// Recent events, shown on the dashboard
const int EVENT_MAX = 10;
String eventText[EVENT_MAX];
unsigned long eventTime[EVENT_MAX];
int eventHead = 0, eventCount = 0;

String moduleLine  = "";             // line currently coming from the SIM900A
String userLine    = "";             // line being typed in the Serial Monitor
String smsSender   = "";             // sender of the SMS being received
bool   smsTextNext = false;          // true right after an SMS header line

// Declared here so it can have default values
String sendAT(const char *cmd, unsigned long timeout = 2000, bool show = true);


// ---------------- The dashboard page (sent to the phone) ----------------
const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Safety Dashboard</title>
<style>
:root{--bg:#f3f4f6;--card:#fff;--text:#111827;--muted:#6b7280;--line:#e5e7eb;
--ok:#15803d;--okbg:#dcfce7;--bad:#b91c1c;--badbg:#fee2e2;--warn:#a16207;--warnbg:#fef9c3;--accent:#2563eb}
@media (prefers-color-scheme:dark){:root{--bg:#0b0d12;--card:#151922;--text:#e5e7eb;--muted:#9ca3af;--line:#262b36;
--ok:#4ade80;--okbg:#0f2a1a;--bad:#f87171;--badbg:#3b1212;--warn:#facc15;--warnbg:#332a07;--accent:#7aa2ff}}
*{box-sizing:border-box}
body{margin:0;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text);-webkit-text-size-adjust:100%}
header{display:flex;justify-content:space-between;align-items:center;gap:8px;padding:14px 16px 10px;max-width:960px;margin:0 auto}
h1{font-size:18px;margin:0}
.live{font-size:13px;color:var(--muted);white-space:nowrap}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:var(--muted);margin-right:6px}
.dot.on{background:var(--ok)}.dot.off{background:var(--bad)}
main{padding:0 16px 28px;max-width:960px;margin:0 auto}
.banner{border-radius:14px;padding:16px;background:var(--okbg);color:var(--ok)}
.banner b{display:block;font-size:20px}
.banner span{display:block;margin-top:4px;font-size:14px;opacity:.9}
.banner.bad{background:var(--badbg);color:var(--bad);animation:pulse 1.2s infinite}
.banner.warn{background:var(--warnbg);color:var(--warn)}
@keyframes pulse{50%{opacity:.7}}
.btns{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin:12px 0}
button,a.btn{border:0;border-radius:12px;padding:14px 6px;font:600 15px system-ui,sans-serif;color:#fff;cursor:pointer;
text-align:center;text-decoration:none;display:block;user-select:none;-webkit-user-select:none}
button:active{transform:scale(.97)}
.red{background:#dc2626}.gray{background:#4b5563}.blue{background:#2563eb}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(270px,1fr));gap:12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px 16px}
.card h2{margin:0 0 6px;font-size:12px;letter-spacing:.06em;text-transform:uppercase;color:var(--muted)}
.big{font-size:40px;font-weight:700;line-height:1.1}
.mid{font-size:24px;font-weight:700}
.unit{font-size:15px;color:var(--muted);font-weight:500;margin-left:4px}
.row{display:flex;justify-content:space-between;gap:10px;padding:7px 0;border-top:1px solid var(--line);font-size:14px}
.row>:first-child{color:var(--muted);white-space:nowrap}
.row>:last-child{text-align:right}
.ok{color:var(--ok)}.bad{color:var(--bad)}.warn{color:var(--warn)}.muted{color:var(--muted)}
.bar{height:8px;border-radius:4px;background:var(--line);overflow:hidden;margin:10px 0 4px}
.bar div{height:100%;width:0;background:var(--ok);transition:width .4s}
.dials{display:flex;justify-content:space-around;margin-top:12px;text-align:center;font-size:13px}
.dial{width:58px;height:58px;border-radius:50%;border:2px solid var(--line);position:relative;margin:0 auto 6px}
.needle{position:absolute;left:calc(50% - 1px);top:4px;width:2px;height:23px;background:var(--accent);
border-radius:2px;transform-origin:50% 100%;transition:transform .4s}
.sig{display:inline-flex;gap:2px;align-items:flex-end;height:14px;margin-left:6px;vertical-align:-1px}
.sig i{width:4px;border-radius:1px;background:var(--line)}
.sig i.on{background:var(--ok)}
ul{list-style:none;margin:0;padding:0}
li{padding:7px 0;border-top:1px solid var(--line);font-size:14px}
li:first-child{border-top:0}
li small{color:var(--muted);margin-right:8px}
footer{color:var(--muted);font-size:12px;text-align:center;margin-top:14px}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#111827;color:#fff;padding:10px 14px;
border-radius:10px;font-size:14px;opacity:0;transition:opacity .3s;pointer-events:none}
#toast.show{opacity:.95}
</style>
</head>
<body>
<header><h1>Women Safety Device</h1><div class="live"><span id="dot" class="dot"></span><span id="live">Connecting...</span></div></header>
<main>
<div id="banner" class="banner"><b id="bt">Connecting...</b><span id="bs">Waiting for the device</span></div>

<div class="btns">
<button class="red"  onclick="press(this,'saveme')">SAVE ME</button>
<button class="gray" onclick="press(this,'stop')">STOP</button>
<button class="blue" onclick="press(this,'sms')">Send location</button>
</div>

<div class="grid">
<section class="card"><h2>Heart</h2>
<div><span id="bpm" class="big">--</span><span class="unit">BPM</span></div>
<div class="row"><span>SpO2</span><b id="spo2">--</b></div>
<div class="row"><span>Sensor</span><span id="hs">--</span></div>
</section>

<section class="card"><h2>Location</h2>
<div class="row"><span>Latitude</span><b id="lat">--</b></div>
<div class="row"><span>Longitude</span><b id="lng">--</b></div>
<div class="row"><span>GPS</span><span id="gs">--</span></div>
<a id="map" class="btn blue" style="display:none;margin-top:10px" target="_blank" rel="noopener">Open in Google Maps</a>
</section>

<section class="card"><h2>Posture</h2>
<div id="ps" class="mid">--</div>
<div class="bar"><div id="tb"></div></div>
<div class="row"><span>Tilt from upright</span><b id="tilt">--</b></div>
<div class="row"><span>Force now / peak</span><b id="force">--</b></div>
<div class="dials">
<div><div class="dial"><div class="needle" id="nx"></div></div>X <b id="ax">--</b></div>
<div><div class="dial"><div class="needle" id="ny"></div></div>Y <b id="ay">--</b></div>
<div><div class="dial"><div class="needle" id="nz"></div></div>Z <b id="az">--</b></div>
</div>
</section>

<section class="card"><h2>Device</h2>
<div class="row"><span>Voice module</span><span id="voice">--</span></div>
<div class="row"><span>GSM</span><span id="gsm">--</span></div>
<div class="row"><span>Alerts go to</span><span id="to">--</span></div>
<div class="row"><span>Last SMS</span><span id="sms">--</span></div>
<div class="row"><span>Phones on Wi-Fi</span><span id="ph">--</span></div>
<div class="row"><span>Uptime</span><span id="up">--</span></div>
</section>

<section class="card"><h2>Recent events</h2><ul id="ev"><li class="muted">No events yet</li></ul></section>
</div>
<footer>Updates every second. The Google Maps button needs mobile data.</footer>
</main>
<div id="toast"></div>

<script>
const $=id=>document.getElementById(id);
let wasEmg=false,busy=false,armedBtn=null,armTimer=null;

function hms(s){s=Math.max(0,Math.floor(s));const h=Math.floor(s/3600),m=Math.floor(s/60)%60,x=s%60;
return h+':'+(m<10?'0':'')+m+':'+(x<10?'0':'')+x;}
function put(id,text,cls){const e=$(id);e.textContent=text;if(cls!==undefined)e.className=cls;}
function toast(t){const e=$('toast');e.textContent=t;e.classList.add('show');
clearTimeout(toast.t);toast.t=setTimeout(()=>e.classList.remove('show'),2500);}

// Buttons need two taps, so a stray touch can't send an SMS
function press(btn,c){
  if(armedBtn!==btn){disarm();armedBtn=btn;btn.dataset.label=btn.textContent;
    btn.textContent='Tap again to confirm';armTimer=setTimeout(disarm,3000);return;}
  disarm();send(c);
}
function disarm(){if(armedBtn){armedBtn.textContent=armedBtn.dataset.label;armedBtn=null;}clearTimeout(armTimer);}
async function send(c){
  try{
    const r=await fetch('/cmd',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'c='+c});
    if(!r.ok)throw new Error();
    toast(c==='saveme'?'Emergency started':c==='stop'?'Alert stopped':'Location SMS requested');
    refresh();
  }catch(e){toast('Could not reach the device');}
}

function render(d){
  // Status banner
  const b=$('banner');
  if(d.emg){
    b.className='banner bad';
    put('bt','EMERGENCY ACTIVE \u00B7 '+hms(d.emgFor));
    put('bs',d.emgSending?'Sending the emergency SMS...':
      (d.next>=0?'SMS sent \u00B7 next location update in '+hms(d.next):'Emergency SMS sent'));
  }else if(d.stopSending){
    b.className='banner warn';put('bt','Alert stopped');put('bs','Sending the "stopped" SMS...');
  }else if(d.mpuAlert){
    b.className='banner warn';put('bt',d.mpuAlert);put('bs','Sending the alert SMS...');
  }else if(!d.armed&&d.pinHigh&&!d.vBoot){
    b.className='banner warn';put('bt','Voice alert not ready');
    put('bs','The voice pin has been HIGH since start-up. Say "STOP" once.');
  }else{
    b.className='banner';put('bt','All clear');
    put('bs',d.armed?'Listening for "HELP ME" or "EMERGENCY"':'Voice module starting...');
  }
  if(d.emg&&!wasEmg&&navigator.vibrate)navigator.vibrate([400,200,400]);
  wasEmg=d.emg;
  document.title=d.emg?'EMERGENCY - Safety':'Safety Dashboard';

  // Heart
  if(!d.hOk){put('bpm','--');put('spo2','--');put('hs','Sensor not found','bad');}
  else if(!d.finger){put('bpm','--');put('spo2','--');put('hs','Place a finger on the sensor','muted');}
  else{put('bpm',d.bpmOk?d.bpm:'--');put('spo2',d.spo2Ok?d.spo2+' %':'measuring...');
    put('hs',d.bpmOk?'Reading':'Measuring...','ok');}

  // Location
  const m=$('map');
  if(!d.gData){put('lat','--');put('lng','--');put('gs','No data yet \u00B7 listening on GPIO'+d.gPin,'bad');m.style.display='none';}
  else if(!d.gValid){put('lat','--');put('lng','--');put('gs','Waiting for a fix ('+d.sats+' satellites)','warn');m.style.display='none';}
  else{
    put('lat',d.lat.toFixed(6));put('lng',d.lng.toFixed(6));
    put('gs',d.fix?'Fix OK \u00B7 '+d.sats+' satellites':'Last known \u00B7 '+hms(d.gAge)+' ago',d.fix?'ok':'warn');
    m.href='https://maps.google.com/?q='+d.lat.toFixed(6)+','+d.lng.toFixed(6);m.style.display='block';
  }

  // Posture and angles
  if(!d.mOk){put('ps','Sensor not found','mid bad');}
  else{
    put('ps',d.fallen?'Tilted / fallen':'Upright',d.fallen?'mid bad':'mid ok');
    const tb=$('tb');tb.style.width=Math.min(100,d.tilt/90*100)+'%';
    tb.style.background=d.fallen?'var(--bad)':'var(--ok)';
    put('tilt',d.tilt+'\u00B0');
    put('force',d.g.toFixed(2)+' g / '+d.peak.toFixed(2)+' g');
    [['x','ax','nx'],['y','ay','ny'],['z','az','nz']].forEach(a=>{
      put(a[1],d[a[0]].toFixed(1)+'\u00B0');$(a[2]).style.transform='rotate('+d[a[0]]+'deg)';});
  }

  // Device
  let vt='Listening (pin LOW)',vc='ok';
  if(!d.armed){
    if(d.pinHigh&&!d.vBoot){vt='Pin HIGH - say STOP once';vc='warn';}
    else{vt='Starting...';vc='muted';}
  }else if(d.voiceHigh){vt=d.emg?'Alert heard (pin HIGH)':'Pin still HIGH - say STOP';vc='bad';}
  put('voice',vt,vc);
  const g=$('gsm');
  if(!d.gsmOk){g.className='bad';g.textContent='Not ready';}
  else{
    const s=d.sig,n=(s<0||s==99)?0:s>=20?4:s>=15?3:s>=10?2:s>=2?1:0;
    g.className='ok';g.textContent='Ready';
    const sig=document.createElement('span');sig.className='sig';
    for(let i=1;i<=4;i++){const bar=document.createElement('i');bar.style.height=(3+i*3)+'px';
      if(i<=n)bar.className='on';sig.appendChild(bar);}
    g.appendChild(sig);
  }
  put('to',d.to);
  if(d.smsAgo<0)put('sms','None yet','muted');
  else put('sms',(d.smsOk?'Sent ':'FAILED ')+hms(d.smsAgo)+' ago ('+d.smsWhy+')',d.smsOk?'ok':'bad');
  put('ph',d.phones);
  put('up',hms(d.up));

  // Recent events
  const ul=$('ev');ul.textContent='';
  if(!d.events.length){const li=document.createElement('li');li.className='muted';li.textContent='No events yet';ul.appendChild(li);}
  d.events.forEach(e=>{const li=document.createElement('li');const t=document.createElement('small');
    t.textContent=hms(e.t)+' ago';li.appendChild(t);li.appendChild(document.createTextNode(e.m));ul.appendChild(li);});
}

async function refresh(){
  if(busy)return;busy=true;
  const ctl=new AbortController();const timer=setTimeout(()=>ctl.abort(),3000);
  try{
    const r=await fetch('/data',{cache:'no-store',signal:ctl.signal});
    render(await r.json());
    $('dot').className='dot on';put('live','Live');
  }catch(e){
    $('dot').className='dot off';put('live','Offline - check Wi-Fi');
  }finally{clearTimeout(timer);busy=false;}
}
refresh();setInterval(refresh,1000);
</script>
</body>
</html>
)rawliteral";


void setup() {
  Serial.begin(115200);
  gsm.begin(9600, SERIAL_8N1, 16, 17);
  gpsListen(0);                      // GPS: GPIO4 at 9600 first, then the other pins/speeds
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(VOICE_PIN, INPUT_PULLDOWN);  // reads LOW if the voice wire comes loose

  Serial.println(F("\n========== WOMEN SAFETY DEVICE - starting =========="));
  logEvent("Device started");
  startWiFi();                       // the dashboard works from here on
  mpuReady   = initMPU();            // about 1 s: keep the device still
  heartReady = initHeart();
  smartDelay(4000);                  // the SIM900A takes a few seconds to start
  moduleReady = initModule();
  lastInitTry = millis();

  if (!mpuReady)    logEvent("MPU6050 not found");
  if (!heartReady)  logEvent("MAX30100 not found");
  if (!moduleReady) logEvent("GSM not ready");

  lastButton = digitalRead(BUTTON_PIN);
  Serial.println(F("\nSetup done. Voice: wake the module, then say \"HELP ME\" or \"EMERGENCY\"; \"STOP\" ends the alert."));
  Serial.println(F("(The voice alert works once \"[VOICE] ... READY\" has been printed.)"));
  if (webReady) {
    Serial.print(F("Dashboard: connect a phone to Wi-Fi \""));
    Serial.print(AP_SSID);
    Serial.print(F("\" and open http://"));
    Serial.println(WiFi.softAPIP());
  }
  Serial.println(F("Commands: sms | saveme | stop | status | pause | AT..."));
}


void loop() {
  background();

  // Lines from the SIM900A (incoming SMS, restarts, warnings)
  while (gsm.available()) {
    char c = gsm.read();
    Serial.write(c);
    if (c == '\n') {
      handleModuleLine(moduleLine);
      moduleLine = "";
    } else if (c != '\r') {
      moduleLine += c;
    }
  }

  // Lines typed in the Serial Monitor
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (userLine.length() > 0) handleUserLine(userLine);
      userLine = "";
    } else {
      userLine += c;
    }
  }

  bool hasFix = gps.location.isValid() && gps.location.age() < 5000;
  if (hasFix && !loggedFix) {
    loggedFix = true;
    logEvent("GPS fix found");
  }

  // 1) Voice emergency SMS first (retry every 15 s if it fails),
  //    then the "stopped" SMS once the emergency one has gone out
  if (pendingEmergency) {
    if (millis() >= emergencyRetryAt) {
      if (sendLocation(emergencySource.c_str(), VOICE_ALERT_MESSAGE)) {
        pendingEmergency = false;
        lastEmergencyUpdate = millis();
      } else {
        emergencyRetryAt = millis() + 15000;
      }
    }
  } else if (pendingStop && millis() >= stopRetryAt) {
    if (sendLocation("Voice STOP", VOICE_STOP_MESSAGE)) pendingStop = false;
    else stopRetryAt = millis() + 15000;
  }

  // 2) Location updates while the emergency is active
  if (emergencyActive && !pendingEmergency && EMERGENCY_REPEAT_MIN > 0 &&
      millis() - lastEmergencyUpdate >= EMERGENCY_REPEAT_MIN * 60000UL) {
    lastEmergencyUpdate = millis();
    sendLocation("Emergency update", "EMERGENCY update - alert still active");
  }

  // 3) "Send location" pressed on the dashboard
  if (webSmsRequest) {
    webSmsRequest = false;
    sendLocation("Dashboard", SMS_MESSAGE);
  }

  // 4) MPU6050 alert waiting to be sent (retry every 30 s if it fails)
  if (alertText.length() > 0 && millis() >= alertRetryAt) {
    String alert = alertText;
    if (sendLocation("MPU6050 alert", alert)) alertText = "";
    else alertRetryAt = millis() + 30000;
  }

  // 5) First fix after power-on: send once (retry every minute if it fails)
  if (!sentFirstFix && hasFix && millis() >= nextFirstFixTry) {
    String first = emergencyActive ? "EMERGENCY: location found" : SMS_MESSAGE;
    if (sendLocation("First GPS fix", first)) sentFirstFix = true;
    else nextFirstFixTry = millis() + 60000;
  }

  // 6) BOOT button pressed
  bool b = digitalRead(BUTTON_PIN);
  if (b == LOW && lastButton == HIGH) {
    smartDelay(30);                  // ignore contact bounce
    if (digitalRead(BUTTON_PIN) == LOW) sendLocation("Button", SMS_MESSAGE);
  }
  lastButton = b;

  // 7) Timed updates (only if SEND_EVERY_MINUTES is above 0)
  if (SEND_EVERY_MINUTES > 0 && hasFix &&
      millis() - lastTimedSend >= SEND_EVERY_MINUTES * 60000UL) {
    lastTimedSend = millis();
    sendLocation("Timer", SMS_MESSAGE);
  }

  // 8) Keep the SIM900A ready: re-check the signal every 30 s,
  //    and retry the set-up every 2 min if it isn't ready
  if (moduleReady && millis() - lastGsmCheck >= 30000 && !gsm.available()) {
    lastGsmCheck = millis();
    gsmSignal = readSignal();
    if (!isRegistered()) {
      moduleReady = false;
      Serial.println(F("SIM900A: lost the network, reconnecting..."));
      logEvent("GSM lost the network");
    }
  } else if (!moduleReady && millis() - lastInitTry >= 120000) {
    lastInitTry = millis();
    moduleReady = initModule();
  }

  // 9) Phones joining / leaving the dashboard Wi-Fi
  if (webReady && millis() - lastPhoneCheck >= 1000) {
    lastPhoneCheck = millis();
    int phones = WiFi.softAPgetStationNum();
    if (phones != lastPhones) {
      String e = phones > lastPhones ? "Phone joined the Wi-Fi" : "Phone left the Wi-Fi";
      e += " (";
      e += phones;
      e += " connected)";
      Serial.print(F("WiFi: "));
      Serial.println(e);
      logEvent(e);
      lastPhones = phones;
    }
  }

  // 10) Status block
  if (STATUS_PRINT_MS > 0 && !statusPaused && millis() - lastStatus >= STATUS_PRINT_MS) {
    lastStatus = millis();
    printStatus();
  }
}

// Runs all the time, including while waiting on the SIM900A
void background() {
  feedGPS();
  checkVoice();
  checkMotion();
  checkHeart();
  if (webReady) {
    dnsServer.processNextRequest();
    server.handleClient();           // the dashboard keeps working during SMS sending
  }
}


// ---------------- Wi-Fi dashboard ----------------

// Starts the ESP32's own Wi-Fi network and the dashboard web server
void startWiFi() {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) {
    Serial.println(F("WiFi: could not start the network. The password must be at least 8 characters."));
    return;
  }
  delay(200);
  IPAddress ip = WiFi.softAPIP();
  dnsServer.start(53, "*", ip);      // every web address leads to the dashboard

  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.on("/cmd", HTTP_POST, handleCmd);
  server.onNotFound(handleNotFound);
  server.begin();
  webReady = true;

  Serial.print(F("WiFi: network \""));
  Serial.print(AP_SSID);
  Serial.print(F("\" is on. Dashboard: http://"));
  Serial.println(ip);
}

void handleRoot() {
  server.send(200, "text/html", DASHBOARD_HTML);
}

// Phones test for internet by loading special pages; sending those to the
// dashboard makes the phone show "Sign in to network", which opens it
void handleNotFound() {
  String url = "http://";
  url += WiFi.softAPIP().toString();
  url += "/";
  server.sendHeader("Location", url, true);
  server.send(302, "text/plain", "");
}

// Buttons on the dashboard (they only set flags; loop() does the SMS work)
void handleCmd() {
  String c = server.arg("c");
  Serial.print(F("\n[Dashboard] button: "));
  Serial.println(c);
  if (c == "saveme")    startEmergency("Dashboard SAVE ME");
  else if (c == "stop") stopEmergency("Dashboard STOP");
  else if (c == "sms")  webSmsRequest = true;
  else {
    server.send(400, "text/plain", "unknown command");
    return;
  }
  server.send(200, "text/plain", "OK");
}

// Everything the dashboard shows, as JSON
void handleData() {
  unsigned long now = millis();
  bool hasFix = gps.location.isValid() && gps.location.age() < 5000;

  String j;
  j.reserve(2200);
  j += "{\"up\":";          j += now / 1000;
  j += ",\"phones\":";      j += (int)WiFi.softAPgetStationNum();
  j += ",\"to\":\"";        j += jsonEscape(PHONE_NUMBER);  j += "\"";

  // Voice and alerts
  j += ",\"armed\":";       j += voiceArmed ? "true" : "false";
  j += ",\"vBoot\":";       j += (now < VOICE_BOOT_MS) ? "true" : "false";
  j += ",\"pinHigh\":";     j += voiceRaw ? "true" : "false";
  j += ",\"voiceHigh\":";   j += voicePinHigh ? "true" : "false";
  j += ",\"emg\":";         j += emergencyActive ? "true" : "false";
  j += ",\"emgFor\":";      j += emergencyActive ? (now - emergencySince) / 1000 : 0UL;
  j += ",\"emgSending\":";  j += pendingEmergency ? "true" : "false";
  long next = -1;
  if (emergencyActive && !pendingEmergency && EMERGENCY_REPEAT_MIN > 0) {
    unsigned long period  = EMERGENCY_REPEAT_MIN * 60000UL;
    unsigned long elapsed = now - lastEmergencyUpdate;
    next = elapsed >= period ? 0 : (long)((period - elapsed) / 1000);
  }
  j += ",\"next\":";        j += next;
  j += ",\"stopSending\":"; j += pendingStop ? "true" : "false";
  j += ",\"mpuAlert\":\"";  j += jsonEscape(alertText);  j += "\"";

  // GSM
  j += ",\"gsmOk\":";       j += moduleReady ? "true" : "false";
  j += ",\"sig\":";         j += gsmSignal;

  // GPS
  bool valid = gps.location.isValid();
  j += ",\"gData\":";       j += gpsFound ? "true" : "false";
  j += ",\"gPin\":";        j += gpsPin;
  j += ",\"gValid\":";      j += valid ? "true" : "false";
  j += ",\"fix\":";         j += hasFix ? "true" : "false";
  j += ",\"lat\":";         j += String(valid ? gps.location.lat() : 0.0, 6);
  j += ",\"lng\":";         j += String(valid ? gps.location.lng() : 0.0, 6);
  j += ",\"sats\":";        j += (unsigned long)(gps.satellites.isValid() ? gps.satellites.value() : 0);
  j += ",\"gAge\":";        j += (unsigned long)(valid ? gps.location.age() / 1000 : 0);

  // Heart rate
  j += ",\"hOk\":";         j += heartReady ? "true" : "false";
  j += ",\"finger\":";      j += fingerOn ? "true" : "false";
  j += ",\"bpm\":";         j += bpm;
  j += ",\"bpmOk\":";       j += bpmValid() ? "true" : "false";
  j += ",\"spo2\":";        j += spo2;
  j += ",\"spo2Ok\":";      j += spo2Valid() ? "true" : "false";

  // Posture and angles
  j += ",\"mOk\":";         j += mpuReady ? "true" : "false";
  j += ",\"fallen\":";      j += tiltNow > TILT_DEG ? "true" : "false";
  j += ",\"tilt\":";        j += (int)tiltNow;
  j += ",\"g\":";           j += String(lastG, 2);
  j += ",\"peak\":";        j += String(webPeakG > lastG ? webPeakG : lastG, 2);
  webPeakG = 0;
  j += ",\"x\":";           j += String(to360(angleX), 1);
  j += ",\"y\":";           j += String(to360(angleY), 1);
  j += ",\"z\":";           j += String(to360(angleZ), 1);

  // Last SMS
  j += ",\"smsAgo\":";      j += lastSmsTime == 0 ? -1L : (long)((now - lastSmsTime) / 1000);
  j += ",\"smsOk\":";       j += lastSmsOk ? "true" : "false";
  j += ",\"smsWhy\":\"";    j += jsonEscape(lastSmsReason);  j += "\"";

  // Recent events, newest first
  j += ",\"events\":[";
  for (int i = 0; i < eventCount; i++) {
    int k = (eventHead - 1 - i + EVENT_MAX) % EVENT_MAX;
    if (i > 0) j += ",";
    j += "{\"t\":";   j += (now - eventTime[k]) / 1000;
    j += ",\"m\":\""; j += jsonEscape(eventText[k]);  j += "\"}";
  }
  j += "]}";

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

// Makes text safe to put inside JSON quotes
String jsonEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (unsigned int i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if (c == '\n')        out += "\\n";
    else if ((uint8_t)c < 0x20) out += ' ';
    else                       out += c;
  }
  return out;
}

// Keeps the last EVENT_MAX events for the dashboard
void logEvent(const String &text) {
  eventText[eventHead] = text;
  eventTime[eventHead] = millis();
  eventHead = (eventHead + 1) % EVENT_MAX;
  if (eventCount < EVENT_MAX) eventCount++;
}


// ---------------- Voice module (VC-02) ----------------

// Watches the VC-02 TCK pin:
//  1. After power-on the pin must first sit LOW for VOICE_LOW_ARM_MS ("READY").
//     A HIGH pin before that is the module starting up: never an alert.
//  2. Then LOW -> HIGH, held for VOICE_HIGH_MS = "HELP ME" / "EMERGENCY" -> alert.
//     Shorter HIGH blips (for example from the wake word) are ignored.
//  3. HIGH -> LOW, held for VOICE_DEBOUNCE_MS = "STOP" -> the alert ends.
void checkVoice() {
  unsigned long now = millis();
  bool level = digitalRead(VOICE_PIN) == HIGH;

  if (level != voiceRaw) {                        // the pin changed level
    if (voiceArmed && voiceRaw && !voicePinHigh) {  // a HIGH that ended too soon: a blip
      voiceBlips++;
      if (now - voiceChangedAt > voiceBlipMax) voiceBlipMax = now - voiceChangedAt;
    }
    voiceRaw = level;
    voiceChangedAt = now;
  }
  unsigned long held = now - voiceChangedAt;      // how long the pin has had this level

  if (voiceBlips > 0 && now - voiceBlipNote >= 1000) {   // report blips at most once a second
    voiceBlipNote = now;
    Serial.printf("\n[VOICE] Ignored %u short HIGH blip(s), longest %lu ms (an alert needs %lu ms)\n",
                  voiceBlips, voiceBlipMax, VOICE_HIGH_MS);
    voiceBlips = 0;
    voiceBlipMax = 0;
  }

  if (now < VOICE_BOOT_MS) return;                // modules still booting

  // 1) After power-on: wait until the pin has been LOW long enough
  if (!voiceArmed) {
    if (level && !voiceHighNoted) {
      voiceHighNoted = true;
      Serial.println(F("\n[VOICE] TCK pin is HIGH at start-up - ignored, no alert sent."));
      Serial.println(F("[VOICE] Waiting for it to go LOW. If it stays HIGH, say \"STOP\" once."));
      logEvent("Voice pin HIGH at start-up (ignored)");
    } else if (!level && held >= VOICE_LOW_ARM_MS) {
      voiceArmed   = true;
      voicePinHigh = false;
      Serial.println(F("\n[VOICE] Pin is LOW - voice alert READY. Say \"HELP ME\" or \"EMERGENCY\"."));
      logEvent("Voice alert ready");
    }
    return;
  }

  // 2) LOW -> HIGH starts the alert, 3) HIGH -> LOW ends it
  if (level && !voicePinHigh && held >= VOICE_HIGH_MS) {
    voicePinHigh = true;
    Serial.println(F("\n[VOICE] Pin went LOW -> HIGH: \"HELP ME\" / \"EMERGENCY\""));
    startEmergency("Voice alert");
  } else if (!level && voicePinHigh && held >= VOICE_DEBOUNCE_MS) {
    voicePinHigh = false;
    Serial.println(F("\n[VOICE] Pin went HIGH -> LOW: \"STOP\""));
    stopEmergency("Voice STOP");
  }
}

void startEmergency(const char *source) {
  if (emergencyActive) return;                    // already running
  emergencyActive  = true;
  emergencySince   = millis();
  emergencySource  = source;
  pendingEmergency = true;
  emergencyRetryAt = 0;

  String e = "EMERGENCY: ";
  e += source;
  logEvent(e);

  Serial.println(F("\n**************************************************"));
  Serial.print  (F("***  EMERGENCY ALERT  -  "));
  Serial.println(source);
  Serial.println(F("***  Sending SMS with heart rate and location..."));
  Serial.println(F("**************************************************"));
}

void stopEmergency(const char *source) {
  if (!emergencyActive) return;
  emergencyActive = false;
  if (SEND_STOP_SMS) {
    pendingStop = true;
    stopRetryAt = 0;
  }

  String e = "Alert stopped: ";
  e += source;
  logEvent(e);

  Serial.println(F("\n--------------------------------------------------"));
  Serial.print  (F("---  ALERT STOPPED  -  "));
  Serial.println(source);
  Serial.println(F("--------------------------------------------------"));
}


// ---------------- Status block (Serial Monitor) ----------------

void printStatus() {
  bool hasFix = gps.location.isValid() && gps.location.age() < 5000;

  Serial.println(F("\n============== WOMEN SAFETY DEVICE =============="));
  Serial.print(F("Uptime   : "));
  Serial.println(hms(millis()));

  // Dashboard Wi-Fi
  Serial.print(F("WiFi     : "));
  if (!webReady) {
    Serial.println(F("NOT STARTED"));
  } else {
    Serial.print(AP_SSID);
    Serial.print(F("  http://"));
    Serial.print(WiFi.softAPIP());
    Serial.print(F("  ("));
    Serial.print((int)WiFi.softAPgetStationNum());
    Serial.println(F(" phone(s) connected)"));
  }

  // Voice module
  Serial.print(F("Voice    : "));
  if (millis() < VOICE_BOOT_MS)     Serial.println(F("starting..."));
  else if (!voiceArmed && voiceRaw) Serial.println(F("NOT READY - pin HIGH since start-up (say \"STOP\" once)"));
  else if (!voiceArmed)             Serial.println(F("pin LOW - getting ready..."));
  else if (voicePinHigh)            Serial.println(F("pin HIGH - alert command heard"));
  else                              Serial.println(F("READY - pin LOW, say \"HELP ME\" or \"EMERGENCY\""));

  // Alerts
  Serial.print(F("Alert    : "));
  if (emergencyActive) {
    Serial.print(F("EMERGENCY ACTIVE for "));
    Serial.print(hms(millis() - emergencySince));
    if (pendingEmergency) {
      Serial.println(F(" - sending SMS..."));
    } else if (EMERGENCY_REPEAT_MIN > 0) {
      unsigned long period  = EMERGENCY_REPEAT_MIN * 60000UL;
      unsigned long elapsed = millis() - lastEmergencyUpdate;
      Serial.print(F(" - next update in "));
      Serial.println(hms(elapsed >= period ? 0 : period - elapsed));
    } else {
      Serial.println();
    }
  } else if (pendingStop) {
    Serial.println(F("stopped - sending \"stopped\" SMS..."));
  } else if (alertText.length() > 0) {
    Serial.print(F("sending: "));
    Serial.println(alertText);
  } else {
    Serial.println(F("none"));
  }

  // GSM
  Serial.print(F("GSM      : "));
  if (!moduleReady) {
    Serial.println(F("NOT READY (check 5 V 2 A supply, PWR key, SIM, antenna)"));
  } else {
    Serial.print(F("ready, signal "));
    if (gsmSignal < 0 || gsmSignal == 99) {
      Serial.println(F("unknown"));
    } else {
      Serial.print(gsmSignal);
      if (gsmSignal >= 15)      Serial.println(F("/31 (good)"));
      else if (gsmSignal >= 10) Serial.println(F("/31 (ok)"));
      else                      Serial.println(F("/31 (weak)"));
    }
  }

  // GPS
  Serial.print(F("GPS      : "));
  if (!gpsFound) {
    Serial.print(F("NO DATA yet - listening on GPIO"));
    Serial.print(gpsPin);
    Serial.print(F(" at "));
    Serial.print(gpsBaud);
    Serial.println(F(" baud (GPS TX -> GPIO4, VCC -> VIN 5 V, GND -> GND)"));
  } else if (!gps.location.isValid()) {
    Serial.print(F("data OK on GPIO"));
    Serial.print(gpsPin);
    Serial.print(F(", waiting for a fix (needs open sky), satellites "));
    Serial.println(gps.satellites.value());
  } else {
    Serial.print(gps.location.lat(), 6);
    Serial.print(F(", "));
    Serial.print(gps.location.lng(), 6);
    if (hasFix) {
      Serial.print(F("  ("));
      Serial.print(gps.satellites.value());
      Serial.println(F(" satellites)"));
    } else {
      Serial.print(F("  (last known, "));
      Serial.print(hms(gps.location.age()));
      Serial.println(F(" ago)"));
    }
  }

  // Heart rate
  Serial.print(F("Heart    : "));
  if (!heartReady) {
    Serial.println(F("sensor not found (MAX30100 SDA -> GPIO32, SCL -> GPIO33)"));
  } else if (!fingerOn) {
    Serial.printf("no finger on the sensor (IR level %u)\n", (unsigned)(irLevel + 0.5f));
  } else {
    if (bpmValid()) { Serial.print(bpm); Serial.print(F(" BPM")); }
    else            Serial.print(F("measuring BPM..."));
    Serial.print(F(", SpO2 "));
    if (spo2Valid()) { Serial.print(spo2); Serial.print(F(" %")); }
    else             Serial.print(F("measuring..."));
    Serial.printf("  (IR level %u, LEDs: IR %.1f mA, red %.1f mA)\n",
                  (unsigned)(irLevel + 0.5f), LED_MA[irLed], LED_MA[redLed]);
  }

  // Posture and angles
  if (!mpuReady) {
    Serial.println(F("Posture  : sensor not found (MPU6050 SDA -> GPIO21, SCL -> GPIO22)"));
  } else {
    Serial.printf("Posture  : %s, tilt %d deg, %.2f g now, peak %.2f g\n",
                  tiltNow > TILT_DEG ? "TILTED / FALLEN" : "upright",
                  (int)tiltNow, lastG, peakG);
    Serial.printf("Angles   : X %.1f  Y %.1f  Z %.1f\n",
                  to360(angleX), to360(angleY), to360(angleZ));
    peakG = 0;
  }

  // Last SMS
  Serial.print(F("Last SMS : "));
  if (lastSmsTime == 0) {
    Serial.println(F("none yet"));
  } else {
    Serial.print(lastSmsOk ? "sent " : "FAILED ");
    Serial.print(hms(millis() - lastSmsTime));
    Serial.print(F(" ago - "));
    Serial.println(lastSmsReason);
  }
  Serial.println(F("================================================="));
}

// Formats milliseconds as h:mm:ss
String hms(unsigned long ms) {
  unsigned long s = ms / 1000;
  char buf[16];
  snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu", s / 3600, (s / 60) % 60, s % 60);
  return String(buf);
}


// ---------------- Location SMS ----------------

// Texts firstLine + the location to PHONE_NUMBER
bool sendLocation(const char *reason, const String &firstLine) {
  Serial.print(F("\n["));
  Serial.print(reason);
  Serial.println(F("] Sending location SMS..."));

  bool ok = false;
  if (!moduleReady) moduleReady = initModule();   // try again if it wasn't ready
  if (!moduleReady) {
    Serial.println(F("SIM900A not ready, SMS not sent."));
  } else {
    String text = locationText(firstLine);
    Serial.println(text);
    ok = sendSMS(PHONE_NUMBER, text);
  }

  lastSmsTime   = millis();
  lastSmsOk     = ok;
  lastSmsReason = reason;

  String e = ok ? "SMS sent: " : "SMS FAILED: ";
  e += reason;
  logEvent(e);
  return ok;
}

// firstLine + heart rate (if a finger is on the sensor) + latitude/longitude
// + Google Maps link, kept within one SMS (160 characters)
String locationText(const String &firstLine) {
  String s = firstLine;
  s += "\n";

  String vitals = vitalsText();
  if (vitals.length() > 0) {
    s += vitals;
    s += "\n";
  }

  if (!gps.location.isValid()) {
    s += "No GPS fix yet. The location will follow when the GPS gets one.";
    return s;
  }

  unsigned long ageSec = gps.location.age() / 1000;
  if (ageSec > 5) {                               // fix lost: say how old it is
    s += "Last known location (";
    if (ageSec < 120) { s += String(ageSec);      s += " s ago)\n"; }
    else              { s += String(ageSec / 60); s += " min ago)\n"; }
  }

  String lat = String(gps.location.lat(), 6);
  String lng = String(gps.location.lng(), 6);
  String coords = "Lat ";
  coords += lat;  coords += ", Lng ";  coords += lng;  coords += "\n";
  String link = "https://maps.google.com/?q=";
  link += lat;  link += ",";  link += lng;

  if (s.length() + coords.length() + link.length() <= 160) s += coords;  // skip if too long
  s += link;                                      // the link carries the coordinates too
  return s;
}


// ---------------- MAX30100 heart rate and SpO2 ----------------
// No library: the sketch talks to the MAX30100 directly over I2C.
// The MAX30100 flashes a red and an infrared (IR) LED 100 times a second and measures
// how much light comes back from the fingertip; it keeps the last 16 readings in its
// FIFO. Each heartbeat pushes blood into the fingertip, which swallows a little more
// light, so the light level dips once per beat. Blood with more oxygen swallows less
// red light, which gives the SpO2.

// Finds and sets up the MAX30100: first on its own pins (I2C bus 2, GPIO32/33),
// then on the MPU6050's pins (GPIO21/22) in case it is still wired there
bool initHeart() {
  Wire1.begin(HEART_SDA_PIN, HEART_SCL_PIN);
  Wire1.setClock(400000);
  bool found = findHeart(true);
  heartStarted = true;
  heartRetryAt = millis();
  if (!found && heartOtherId != 0) {
    Serial.println(F("MAX30100: NOT FOUND, heart rate is OFF (a different sensor answered, see above)."));
    return false;
  }
  if (!found) {
    Serial.println(F("MAX30100: NOT FOUND, heart rate is OFF (it is looked for again every 5 s)."));
    Serial.println(F("  Check VIN -> 3V3, GND -> GND, SDA -> GPIO32, SCL -> GPIO33."));
    Serial.println(F("  Wired right but still not found? The green MAX30100 board pulls SDA/SCL up"));
    Serial.println(F("  to only 1.8 V: remove its three 4.7k resistors (marked 472) and fit a 4.7k"));
    Serial.println(F("  resistor from SDA to 3V3 and one from SCL to 3V3."));
    scanI2C(Wire1, "GPIO32/33");
    scanI2C(Wire,  "GPIO21/22");
    return false;
  }
  Serial.println(F("MAX30100: ready. Rest a fingertip lightly on it."));
  return true;
}

// Looks for the MAX30100 on GPIO32/33, then on GPIO21/22, and starts it.
// verbose: also report a sensor that answers but is not a MAX30100.
bool findHeart(bool verbose) {
  TwoWire *buses[2] = {&Wire1, &Wire};
  const char *where[2] = {"GPIO32/33 (its own I2C bus)", "GPIO21/22 (shared with the MPU6050)"};
  heartOtherId = 0;
  for (byte i = 0; i < 2; i++) {
    heartBus = buses[i];
    uint8_t id = 0;
    if (!hrmRead(HRM_PART_ID, &id, 1)) continue;            // nothing answers at 0x57 here
    if (id != 0x11) {
      heartOtherId = id;
      if (verbose) {
        Serial.printf("MAX30100: a sensor answers on %s, but its part ID is 0x%02X, not 0x11.\n",
                      where[i], id);
        if (id == 0x15) Serial.println(F("  That is a MAX30102 or MAX30105: use sketch v5 for it."));
      }
      continue;
    }
    if (!hrmStart()) continue;
    if (!verbose) Serial.println();
    Serial.print(F("MAX30100: found on "));
    Serial.print(where[i]);
    Serial.println('.');
    return true;
  }
  heartBus = &Wire1;
  return false;
}

// Resets the MAX30100 and starts it: red + IR LEDs, 100 readings/s, 16 bits, 1.6 ms pulses
bool hrmStart() {
  if (!hrmWrite(HRM_MODE, 0x40)) return false;             // reset
  for (byte i = 0; i < 20; i++) {                          // the reset bit clears itself
    delay(2);
    uint8_t mode = 0x40;
    if (hrmRead(HRM_MODE, &mode, 1) && !(mode & 0x40)) break;
  }
  irLed  = HEART_LED_START;
  redLed = HEART_LED_START;
  bool ok = hrmWrite(HRM_SPO2_CFG, 0x47) &&                // 16 bits, 100 readings/s, 1.6 ms pulses
            hrmWrite(HRM_LED_CFG, (redLed << 4) | irLed) &&
            hrmWrite(HRM_FIFO_WR_PTR, 0) &&                // empty the FIFO
            hrmWrite(HRM_FIFO_OVF, 0) &&
            hrmWrite(HRM_FIFO_RD_PTR, 0) &&
            hrmWrite(HRM_MODE, 0x03);                      // SpO2 mode: start measuring
  fingerOn = false;
  irLevel  = 0;
  heartErrors     = 0;
  heartHzSince    = 0;
  lastHeartSample = millis();
  resetHeart();
  return ok;
}

// Writes one MAX30100 register
bool hrmWrite(uint8_t reg, uint8_t value) {
  heartBus->beginTransmission(HRM_ADDR);
  heartBus->write(reg);
  heartBus->write(value);
  return heartBus->endTransmission() == 0;
}

// Reads len bytes from the MAX30100, starting at register reg (the next registers
// follow, except at the FIFO data register, which keeps giving FIFO bytes)
bool hrmRead(uint8_t reg, uint8_t *buf, uint8_t len) {
  heartBus->beginTransmission(HRM_ADDR);
  heartBus->write(reg);
  if (heartBus->endTransmission(false) != 0) return false;
  if (heartBus->requestFrom(HRM_ADDR, len) != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = heartBus->read();
  return true;
}

// Sets the IR and red LED currents (steps 1-15, see LED_MA)
void setHeartLeds(uint8_t ir, uint8_t red) {
  irLed  = ir;
  redLed = red;
  hrmWrite(HRM_LED_CFG, (red << 4) | ir);
}

// Reads the new readings from the MAX30100 (it makes 100 a second and holds 16).
// Also notices when it stops answering, and looks for it again every 5 s.
void checkHeart() {
  unsigned long now = millis();
  if (!heartStarted || now - lastHeartCheck < 20) return;
  lastHeartCheck = now;

  if (!heartReady) {                              // missing: look for it again every 5 s
    if (now - heartRetryAt >= 5000) {
      heartRetryAt = now;
      if (findHeart(false)) {
        heartReady = true;
        logEvent("MAX30100 found");
      }
    }
    return;
  }

  uint8_t ptr[3];                                 // FIFO write pointer, overflow counter, read pointer
  bool ok = hrmRead(HRM_FIFO_WR_PTR, ptr, 3);
  if (ok) {
    uint8_t n = (ptr[0] - ptr[2]) & 0x0F;         // readings waiting
    uint8_t lost = ptr[1] & 0x0F;                 // readings lost because the FIFO was full
    if (lost > 0) n = 16;                         //   (then all 16 places are full: the pointers are equal)
    if (n > 0) {
      uint8_t data[64];
      ok = hrmRead(HRM_FIFO_DATA, data, n * 4);
      if (ok) {
        for (uint8_t i = 0; i < n; i++) {
          uint16_t ir  = ((uint16_t)data[i * 4]     << 8) | data[i * 4 + 1];
          uint16_t red = ((uint16_t)data[i * 4 + 2] << 8) | data[i * 4 + 3];
          processHeartSample(ir, red);
        }
        if (lost > 0) {                           // the lost readings came after these 16:
          beatGap = true;                         //   don't time a beat across the gap,
          if (lost < 15) heartCount += lost;      //   keep the reading clock right
          else heartHzSince = 0;                  //   (15 = maybe more: measure the rate again)
        }
        lastHeartSample = now;
        measureHeartHz(now);
      }
    }
  }
  if (ok) heartErrors = 0;
  else if (heartErrors < 255) heartErrors++;

  if (heartErrors >= 25 || now - lastHeartSample > 2000) {   // 0.5 s of errors, or 2 s without readings
    heartReady   = false;
    heartRetryAt = now;
    fingerOn     = false;
    resetHeart();
    Serial.println(F("\n[HEART] The MAX30100 stopped answering (loose wire?). Looking for it every 5 s..."));
    logEvent("MAX30100 stopped answering");
  }
}

// Measures how many readings a second the MAX30100 really makes (its own clock can be
// a few % off, and heartbeats are timed by counting readings)
void measureHeartHz(unsigned long now) {
  if (heartHzSince == 0) {
    heartHzSince = now;
    heartHzCount = heartCount;
    return;
  }
  unsigned long ms = now - heartHzSince;
  if (ms < 10000) return;
  float hz = (heartCount - heartHzCount) * 1000.0f / ms;
  if (hz > 85 && hz < 115) heartHz += (hz - heartHz) * 0.5f;
  heartHzSince = now;
  heartHzCount = heartCount;
}

// One reading: finger check, LED brightness, heartbeat and SpO2
void processHeartSample(uint16_t ir, uint16_t red) {
  heartCount++;
  irLevel += (ir - irLevel) * 0.125f;

  // 1) Finger on or off? (the levels scale with the IR LED current)
  float scale = LED_MA[irLed] / LED_MA[HEART_LED_START];
  if (!fingerOn) {
    if (irLevel < FINGER_IR * scale) return;
    fingerOn = true;                              // finger placed: start over
    resetHeart();
    settleUntil = heartCount + 50;                // let the reading steady first (0.5 s),
    learnUntil  = settleUntil + 150;              // then learn how big a beat is (1.5 s)
    return;
  }
  if (irLevel < FINGER_IR * scale * 0.5f) {       // finger lifted
    fingerOn = false;
    resetHeart();
    if (irLed != HEART_LED_START || redLed != HEART_LED_START) {
      setHeartLeds(HEART_LED_START, HEART_LED_START);
    }
    return;
  }

  // 2) Right after a change: only follow the light level
  if (heartCount < settleUntil) {
    irDC  = ir;
    redDC = red;
    irF1 = irF2 = redF1 = redF2 = 0;
    for (byte i = 0; i < SLOPE_LEN; i++) irHist[i] = redHist[i] = stepHist[i] = 0;
    irSlow = 0;
    lastBeatSig = 0;
    return;
  }

  // 3) LED brightness: keep the finger's light level in range (checked 4 times a second)
  gainIrSum  += ir;
  gainRedSum += red;
  if (ir  >= 65000) gainIrFull  = true;
  if (red >= 65000) gainRedFull = true;
  if (++gainCount >= 25) {
    uint8_t newIr  = nextLedStep(irLed,  gainIrSum / 25,  gainIrFull);
    uint8_t newRed = nextLedStep(redLed, gainRedSum / 25, gainRedFull);
    gainIrSum = 0;  gainRedSum = 0;  gainCount = 0;
    gainIrFull = false;  gainRedFull = false;
    if (newIr != irLed || newRed != redLed) {
      if (newIr != irLed) {                       // pulses grow or shrink with the IR LED
        pulseSize *= LED_MA[newIr] / LED_MA[irLed];
        beatGap = true;
      }
      setHeartLeds(newIr, newRed);
      settleUntil = heartCount + 30;
      return;
    }
  }

  // 4) Pulse signal: take away the slow light level (DC), smooth out the noise.
  //    The light level dips at each beat, so the pulse is the signal upside down.
  irDC  += (ir  - irDC)  * 0.03f;
  redDC += (red - redDC) * 0.03f;
  irF1  += ((ir  - irDC)  - irF1)  * 0.3f;
  irF2  += (irF1  - irF2)  * 0.3f;
  redF1 += ((red - redDC) - redF1) * 0.3f;
  redF2 += (redF1 - redF2) * 0.3f;
  float irPulse = -irF2, redPulse = -redF2;

  // 5) Slope sum: the rising steps of the IR pulse over the last 0.12 s, added up
  //    (with slow drifts such as breathing taken out once more)
  irSlow += (irPulse - irSlow) * 0.015f;
  float beatSig = irPulse - irSlow;
  float step = beatSig - lastBeatSig;
  lastBeatSig = beatSig;
  stepHist[histSpot] = step > 0 ? step : 0;
  float slopeSum = 0;
  for (byte i = 0; i < SLOPE_LEN; i++) slopeSum += stepHist[i];
  float irRise  = irPulse  - irHist[histSpot];    // how much each pulse rose in 0.12 s
  float redRise = redPulse - redHist[histSpot];   //   (histSpot holds the oldest reading)
  irHist[histSpot]  = irPulse;
  redHist[histSpot] = redPulse;
  histSpot = (histSpot + 1) % SLOPE_LEN;

  // 6) Heartbeats (and SpO2, once per beat)
  findBeat(slopeSum, irRise, redRise);
}

// LED step that brings a light level back between HEART_LIGHT_LOW and HEART_LIGHT_HIGH
uint8_t nextLedStep(uint8_t step, uint32_t level, bool full) {
  bool tooBright = full || level > HEART_LIGHT_HIGH;
  bool tooDim    = !tooBright && level < HEART_LIGHT_LOW;
  if (!tooBright && !tooDim) return step;
  float want = full ? LED_MA[step] / 2                        // real level unknown: halve it
                    : LED_MA[step] * 32000.0f / (level > 0 ? level : 1);
  uint8_t best = 1;
  for (uint8_t s = 2; s < 16; s++) {              // the step closest to the current wanted
    float d = LED_MA[s] - want, b = LED_MA[best] - want;
    if ((d < 0 ? -d : d) < (b < 0 ? -b : b)) best = s;
  }
  if (tooBright && best >= step) best = step > 1 ? step - 1 : 1;   // at least one step
  if (tooDim    && best <= step) best = step < 15 ? step + 1 : 15;
  return best;
}

// Finds heartbeats: the slope sum shoots up at each beat's quick rise. A beat is a
// slope sum over half the usual size; its peak gives the time of the beat.
void findBeat(float slopeSum, float irRise, float redRise) {
  float minSize = irDC * 0.0003f;                 // smaller rises are noise
  if (minSize < 3) minSize = 3;
  float threshold = pulseSize * 0.5f;
  if (threshold < minSize) threshold = minSize;
  uint32_t since = heartCount - lastBeatAt;       // readings since the last beat
  if (lastBeatAt > 0 && since > 2 * heartHz) pulseSize *= 0.995f;   // no beat for 2 s: lower the bar
  // The next beat can't come sooner than this: 220 BPM at most, and once the heart rate
  // is known, not before 45% of a beat has passed (the beat's own echo comes earlier)
  float minGap = heartHz * 60 / 220;
  if (beatAvg * 0.45f > minGap) minGap = beatAvg * 0.45f;

  if (heartCount < learnUntil) {                  // just after a finger was placed: the biggest
    if (slopeSum > pulseSize) pulseSize = slopeSum;   // rise so far shows how big a beat is
    return;
  }
  if (beatState == 0) {                           // waiting for a beat
    if (slopeSum > threshold && (lastBeatAt == 0 || since >= minGap)) {
      beatState  = 1;
      pulseTop   = slopeSum;
      pulseTopAt = heartCount;
      topIrRise  = irRise;
      topRedRise = redRise;
    }
  } else if (beatState == 1) {                    // rising: follow it to the peak
    if (slopeSum > pulseTop) {
      pulseTop   = slopeSum;
      pulseTopAt = heartCount;
      topIrRise  = irRise;
      topRedRise = redRise;
    } else if (slopeSum < pulseTop * 0.8f) {      // clearly past the peak: a heartbeat
      beatFound(pulseTopAt, pulseTop);
      beatState = 2;
    } else if (heartCount - pulseTopAt > heartHz / 2) {
      beatState = 2;                              // high for 0.5 s: not a heartbeat
    }
  } else if (slopeSum < threshold * 0.5f) {       // the rise is over: wait for the next beat
    beatState = 0;
  }
}

// A heartbeat at reading number `at` (slope sum `size`): update heart rate and SpO2
void beatFound(uint32_t at, float size) {
  // Much bigger than usual (once the usual size is known): the finger moved
  bool moved = rateCount >= RATE_SIZE && size > 2.5f * pulseSize;

  // The usual size of a beat: follows bigger beats quickly and smaller ones slowly,
  // so small echoes don't lower the bar
  if (pulseSize <= 0 || (rateCount < RATE_SIZE && size > pulseSize)) pulseSize = size;  // still learning
  else if (size > 2 * pulseSize) pulseSize *= 1.25f;                      // much bigger: grow slowly
  else if (size > pulseSize)     pulseSize += (size - pulseSize) * 0.5f;
  else                           pulseSize += (size - pulseSize) * 0.15f;

  if (moved) {                                    // not used for heart rate or SpO2: while the
    lastBeatAt = at;                              // finger moves, the dashboard shows "Measuring"
    beatGap = true;
    return;
  }

  // SpO2: how much the red light rose with this beat, compared with the IR light,
  // each as a share of its light level
  if (topIrRise > 0 && topRedRise > 0 && irDC > 0 && redDC > 0) {
    float irPart = topIrRise / irDC, redPart = topRedRise / redDC;
    float r = redPart / irPart;
    if (r > 0.15f && r < 2.0f) {                  // skip a beat that was clearly disturbed
      spo2Ir[spo2Spot]  = irPart;
      spo2Red[spo2Spot] = redPart;
      spo2Spot = (spo2Spot + 1) % SPO2_BEATS;
      if (spo2Filled < SPO2_BEATS) spo2Filled++;
      if (spo2Filled == SPO2_BEATS) calcSpO2();
    }
  }

  if (lastBeatAt > 0 && !beatGap) {
    uint32_t gap = at - lastBeatAt;               // readings since the last heartbeat
    float rate = 60.0f * heartHz / gap;
    if (rate > 30 && rate < 220) {
      beatIntervals[rateSpot] = (uint16_t)gap;
      rateSpot = (rateSpot + 1) % RATE_SIZE;
      if (rateCount < RATE_SIZE) rateCount++;
      // Average of the last 4, leaving out the shortest and the longest
      // (so one missed or one extra beat doesn't throw the heart rate off)
      uint32_t sum = 0;
      uint16_t shortest = 0xFFFF, longest = 0;
      for (byte i = 0; i < rateCount; i++) {
        sum += beatIntervals[i];
        if (beatIntervals[i] < shortest) shortest = beatIntervals[i];
        if (beatIntervals[i] > longest)  longest  = beatIntervals[i];
      }
      float avg = rateCount >= 3 ? (float)(sum - shortest - longest) / (rateCount - 2)
                                 : (float)sum / rateCount;
      if (rateCount >= RATE_SIZE) beatAvg = avg;
      bpm = (int)(60.0f * heartHz / avg + 0.5f);
      bpmTime = millis();
    }
  }
  lastBeatAt = at;
  beatGap = false;
}

// SpO2 from the last 4 beats, worked out at every beat.
// R = (red rise / red level) / (IR rise / IR level); Maxim's curve turns R into SpO2.
void calcSpO2() {
  float irSum = 0, redSum = 0;
  for (byte i = 0; i < SPO2_BEATS; i++) {
    irSum  += spo2Ir[i];
    redSum += spo2Red[i];
  }
  if (irSum <= 0) return;
  float r = redSum / irSum;
  if (r < 0.2f || r > 1.3f) return;               // not a believable reading
  float s = r < 0.337f ? 100 : -45.060f * r * r + 30.354f * r + 94.845f;
  if (s < 70) return;
  spo2 = (int)(s + 0.5f);
  if (spo2 > 100) spo2 = 100;
  spo2Time = millis();
}

// Clears the heart rate and SpO2 (finger placed or lifted, sensor restarted)
void resetHeart() {
  bpm = 0;  spo2 = 0;
  rateCount = 0;  rateSpot = 0;  beatAvg = 0;
  beatState = 0;  pulseSize = 0;  lastBeatAt = 0;  beatGap = false;
  gainIrSum = 0;  gainRedSum = 0;  gainCount = 0;
  gainIrFull = false;  gainRedFull = false;
  resetSpO2();
}

// Forgets the beats collected for SpO2
void resetSpO2() {
  spo2Spot = 0;
  spo2Filled = 0;
}

bool bpmValid()  { return fingerOn && bpm > 0 && rateCount >= RATE_SIZE && millis() - bpmTime < 4000; }
bool spo2Valid() { return bpmValid() && spo2 > 0 && millis() - spo2Time < 5000; }  // only with a steady pulse

// "Heart 72 BPM, SpO2 97%" for the SMS, or "" when there is no reading
String vitalsText() {
  if (!bpmValid()) return "";
  String v = "Heart ";
  v += String(bpm);
  v += " BPM";
  if (spo2Valid()) {
    v += ", SpO2 ";
    v += String(spo2);
    v += "%";
  }
  return v;
}


// ---------------- MPU6050 ----------------

// Finds and sets up the MPU6050, then records the start-up ("upright")
// position and the gyro's zero point
bool initMPU() {
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  bool found = false;
  const uint8_t candidates[] = {0x68, 0x69};
  for (uint8_t addr : candidates) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      mpuAddr = addr;
      found = true;
      break;
    }
  }
  if (!found) {
    Serial.println(F("MPU6050: NOT FOUND, fall/impact alerts are OFF."));
    Serial.println(F("  Check VCC -> 3V3, GND -> GND, SDA -> GPIO21, SCL -> GPIO22."));
    scanI2C(Wire, "GPIO21/22");
    return false;
  }

  writeReg(0x6B, 0x00);   // PWR_MGMT_1: wake up (it powers up asleep)
  delay(100);
  writeReg(0x1A, 0x01);   // CONFIG: ~184 Hz low-pass, keeps short knocks visible
  writeReg(0x1B, 0x08);   // GYRO_CONFIG: +-500 deg/s
  writeReg(0x1C, 0x10);   // ACCEL_CONFIG: +-8 g

  // Average about 1 s of readings while it is still
  float sx = 0, sy = 0, sz = 0, sgx = 0, sgy = 0, sgz = 0;
  int n = 0;
  for (int i = 0; i < 100; i++) {
    float x, y, z, rx, ry, rz;
    if (readMPU(x, y, z, rx, ry, rz)) {
      sx  += x;   sy  += y;   sz  += z;
      sgx += rx;  sgy += ry;  sgz += rz;
      n++;
    }
    smartDelay(10);
  }
  float len = sqrt(sx * sx + sy * sy + sz * sz);
  if (n == 0 || len < 0.1) {
    Serial.println(F("MPU6050: no readings, fall/impact alerts are OFF."));
    return false;
  }
  restX = sx / len;  restY = sy / len;  restZ = sz / len;   // "upright" unit vector
  fx = sx / n;       fy = sy / n;       fz = sz / n;
  gyroOffX = sgx / n;  gyroOffY = sgy / n;  gyroOffZ = sgz / n;

  // Starting angles from gravity; Z starts at 0
  angleX = atan2(fy, fz) * RAD_TO_DEG;
  angleY = atan2(-fx, fz) * RAD_TO_DEG;
  angleZ = 0;
  lastAngleMicros = micros();

  Serial.println(F("MPU6050: found on GPIO21/22, fall and impact alerts ON."));
  return true;
}

// Lists the I2C addresses that answer on a bus, to help find wiring problems
void scanI2C(TwoWire &bus, const char *pins) {
  Serial.print(F("  I2C check on "));
  Serial.print(pins);
  Serial.print(F(": "));
  int found = 0;
  bool stuck = false;
  unsigned long start = millis();
  for (uint8_t addr = 0x08; addr < 0x78 && !stuck; addr++) {
    bus.beginTransmission(addr);
    if (bus.endTransmission() == 0) {
      Serial.printf("0x%02X ", addr);
      found++;
    }
    stuck = millis() - start > 1500;         // a healthy bus checks every address in ~20 ms
  }
  if (stuck)           Serial.print(F("the bus is not responding (SDA/SCL shorted or swapped?)"));
  else if (found == 0) Serial.print(F("nothing answers (check VCC, GND, SDA and SCL)"));
  Serial.println(F("   [MPU6050 = 0x68 or 0x69, MAX30100 = 0x57]"));
}

// 200 times a second (also while the SIM900A is busy): angles, knocks and tilt
void checkMotion() {
  if (!mpuReady || millis() - lastMotionRead < 5) return;
  lastMotionRead = millis();

  float x, y, z, rx, ry, rz;
  if (!readMPU(x, y, z, rx, ry, rz)) return;

  updateAngles(x, y, z, rx, ry, rz);

  bool canAlert = alertText.length() == 0 && millis() >= alertsAllowedAt;

  // 1) Impact: total acceleration far above the 1 g of gravity
  lastG = sqrt(x * x + y * y + z * z);
  if (lastG > peakG)    peakG = lastG;
  if (lastG > webPeakG) webPeakG = lastG;
  if (lastG > IMPACT_G && canAlert) {
    String a = "ALERT: Impact detected (";
    a += String(lastG, 1);
    a += " g)";
    queueAlert(a);
    return;
  }

  // 2) Tilt: smoothed gravity direction compared with the start-up position
  fx += 0.02 * (x - fx);                 // smoothing ignores short shakes
  fy += 0.02 * (y - fy);
  fz += 0.02 * (z - fz);
  tiltNow = angleFromRest();

  if (tiltNow > TILT_DEG) {
    if (tiltSince == 0) tiltSince = millis();
    if (!tiltAlerted && canAlert && millis() - tiltSince >= TILT_SECONDS * 1000UL) {
      String a = "ALERT: Tipped over (";
      a += String((int)tiltNow);
      a += " deg)";
      queueAlert(a);
      tiltAlerted = true;
    }
  } else {
    tiltSince = 0;
    if (tiltNow < TILT_DEG - 15) tiltAlerted = false;   // upright again: re-arm
  }
}

// X and Y: 98% gyro (smooth) + 2% gravity (removes drift). Z: gyro only.
void updateAngles(float x, float y, float z, float rx, float ry, float rz) {
  unsigned long now = micros();
  float dt = (now - lastAngleMicros) / 1000000.0;   // seconds since the last reading
  lastAngleMicros = now;
  if (dt > 0.5) return;                              // skip after a long gap

  float accX = atan2(y, z) * RAD_TO_DEG;             // angles from gravity
  float accY = atan2(-x, z) * RAD_TO_DEG;

  angleX = blend(angleX + rx * dt, accX);
  angleY = blend(angleY + ry * dt, accY);
  angleZ = wrap180(angleZ + rz * dt);
}

// Mixes the gyro angle with a little of the gravity angle, across the 180/-180 jump
float blend(float gyroAngle, float accAngle) {
  float diff = wrap180(accAngle - gyroAngle);
  return wrap180(gyroAngle + 0.02 * diff);
}

// Keeps an angle between -180 and 180
float wrap180(float a) {
  while (a > 180)   a -= 360;
  while (a <= -180) a += 360;
  return a;
}

// Turns -180..180 into 0..360
float to360(float a) {
  float r = fmod(a + 360.0, 360.0);
  if (r >= 359.95) r = 0;              // show 0.0 instead of 360.0
  return r;
}

// Stores an MPU6050 alert for loop() to send, and starts the cooldown
void queueAlert(const String &text) {
  alertText       = text;
  alertRetryAt    = 0;
  alertsAllowedAt = millis() + ALERT_COOLDOWN_S * 1000UL;
  logEvent(text);
  Serial.print(F("\n*** "));
  Serial.println(text);
}

// Angle in degrees between the smoothed gravity direction and "upright"
float angleFromRest() {
  float len = sqrt(fx * fx + fy * fy + fz * fz);
  if (len < 0.1) return 0;                       // free fall: no direction
  float c = (fx * restX + fy * restY + fz * restZ) / len;
  if (c > 1)  c = 1;
  if (c < -1) c = -1;
  return acos(c) * 180.0 / PI;
}

// Reads acceleration (g) and rotation speed (deg/s, zero-corrected) in one go
bool readMPU(float &x, float &y, float &z, float &rx, float &ry, float &rz) {
  Wire.beginTransmission(mpuAddr);
  Wire.write(0x3B);                              // ACCEL_XOUT_H, first data register
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(mpuAddr, (uint8_t)14) != 14) return false;

  int16_t raw[7];                                // accel X Y Z, temperature, gyro X Y Z
  for (int i = 0; i < 7; i++) {
    uint8_t hi = Wire.read();
    uint8_t lo = Wire.read();
    raw[i] = (int16_t)((hi << 8) | lo);
  }
  x  = raw[0] / 4096.0;                          // +-8 g range: 4096 per g
  y  = raw[1] / 4096.0;
  z  = raw[2] / 4096.0;
  rx = raw[4] / 65.5 - gyroOffX;                 // +-500 deg/s range: 65.5 per deg/s
  ry = raw[5] / 65.5 - gyroOffY;
  rz = raw[6] / 65.5 - gyroOffZ;
  return true;
}

void writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(mpuAddr);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}


// ---------------- Incoming messages and commands ----------------

// Watches the SIM900A's output: "LOCATION" SMS, restarts and supply warnings
void handleModuleLine(String line) {
  line.trim();
  if (line.length() == 0) return;

  // The SIM900A restarted ("RDY") or switched itself off. Usually its 5 V supply
  // dipped while it was transmitting. Set it up again in about 10 s.
  if (line == "RDY" || line.indexOf("POWER DOWN") >= 0) {
    Serial.println(F("\n[SIM900A] Restarted or switched off - setting it up again in 10 s."));
    Serial.println(F("[SIM900A] If this keeps happening, its 5 V supply is too weak (needs 2 A)."));
    if (line == "RDY") {
      logEvent("GSM module restarted");
    } else {
      String e = "GSM module switched off: ";
      e += line;
      logEvent(e);
    }
    moduleReady = false;
    lastInitTry = millis() - 110000;              // the set-up runs again 10 s from now
    return;
  }

  // "UNDER-VOLTAGE WARNNING" (the SIM900A's own spelling) or "OVER-VOLTAGE ..."
  if (line.startsWith("UNDER-VOLTAGE") || line.startsWith("OVER-VOLTAGE")) {
    if (lastVoltageWarn == 0 || millis() - lastVoltageWarn >= 60000) {   // once a minute at most
      lastVoltageWarn = millis();
      Serial.println(F("\n[SIM900A] Supply voltage warning: use a 5 V 2 A supply with short, thick wires."));
      logEvent(line.startsWith("UNDER") ? "GSM supply voltage too LOW" : "GSM supply voltage too HIGH");
    }
    return;
  }

  // New SMS header, e.g.  +CMT: "+918807200577","","26/11/05,17:40:12+22"
  if (line.startsWith("+CMT:")) {
    int q1 = line.indexOf('"');
    int q2 = line.indexOf('"', q1 + 1);
    if (q1 >= 0 && q2 > q1) smsSender = line.substring(q1 + 1, q2);
    else                    smsSender = "";
    smsTextNext = true;                           // the next line is the message text
    return;
  }

  if (smsTextNext) {
    smsTextNext = false;
    String text = line;
    text.toUpperCase();
    if (text.startsWith("LOC")) {                 // LOCATION, LOC ...
      if (sameNumber(smsSender, PHONE_NUMBER)) {
        logEvent("LOCATION request by SMS");
        sendLocation("SMS request", SMS_MESSAGE);
      } else {
        Serial.println(F("[LOCATION request ignored: not from PHONE_NUMBER]"));
      }
    }
  }
}

// Serial Monitor commands; anything else goes to the SIM900A as an AT command
void handleUserLine(String line) {
  line.trim();
  String cmd = line;
  cmd.toLowerCase();
  if (cmd == "sms") {
    sendLocation("Serial Monitor", SMS_MESSAGE);
  } else if (cmd == "saveme") {
    startEmergency("Serial Monitor test");
  } else if (cmd == "stop") {
    stopEmergency("Serial Monitor test");
  } else if (cmd == "status") {
    printStatus();
  } else if (cmd == "pause") {
    statusPaused = !statusPaused;
    if (statusPaused) Serial.println(F("Status block paused (type 'pause' again to resume)"));
    else              Serial.println(F("Status block resumed"));
  } else {
    Serial.print(F(">> "));
    Serial.println(line);
    gsm.println(line);
  }
}


// ---------------- SIM900A ----------------

// Checks the SIM900A, the SIM card and the network. True when ready to send.
bool initModule() {
  bool alive = false;
  for (int i = 0; i < 15 && !alive; i++) {                   // it can take ~10 s to start
    alive = sendAT("AT", 1000, false).indexOf("OK") >= 0;   // also syncs its auto-baud
  }
  if (!alive) {
    Serial.println(F("SIM900A: no reply. Check: 5 V 2 A supply, PWR key (LEDs on?),"));
    Serial.println(F("         3VT -> GPIO16, 3VR -> GPIO17, and a common GND."));
    return false;
  }
  sendAT("ATE0");                                            // echo off

  // Many SIM900A boards start in auto-baud mode (+IPR: 0) and stay silent after a
  // restart until they get an "AT". Fix the rate at 9600 and save it (done once).
  if (sendAT("AT+IPR?", 1000, false).indexOf("+IPR: 0") >= 0) {
    sendAT("AT+IPR=9600");
    sendAT("AT&W");
    Serial.println(F("SIM900A: baud rate fixed at 9600 and saved."));
  }

  bool simReady = false;
  for (int i = 0; i < 5 && !simReady; i++) {
    simReady = sendAT("AT+CPIN?", 2000, false).indexOf("READY") >= 0;
    if (!simReady) smartDelay(1000);
  }
  if (!simReady) {
    Serial.println(F("SIM900A: SIM card not ready. Reseat it and remove any PIN lock."));
    return false;
  }

  Serial.print(F("SIM900A: waiting for the network"));
  bool registered = false;
  for (int i = 0; i < 30 && !registered; i++) {
    registered = isRegistered();
    if (!registered) {
      Serial.print('.');
      smartDelay(2000);
    }
  }
  Serial.println();
  gsmSignal = readSignal();
  lastGsmCheck = millis();
  Serial.print(F("SIM900A: signal "));
  Serial.print(gsmSignal);
  Serial.println(F("/31 (10-31 good, 99 none)"));
  if (!registered) {
    Serial.println(F("SIM900A: not on the network. Check: 2G SIM (not Jio), antenna, 2 A supply."));
    return false;
  }
  Serial.println(F("SIM900A: on the network."));
  sendAT("AT+CMGF=1");                                       // SMS text mode
  sendAT("AT+CSCS=\"IRA\"");                                 // plain ASCII text
  sendAT("AT+CNMI=2,2,0,0,0");                               // show incoming SMS right away

  String e = "GSM ready, signal ";
  e += gsmSignal;
  logEvent(e);
  return true;
}

// Signal strength from AT+CSQ: 0-31, 99 = unknown, -1 = no reply
int readSignal() {
  String r = sendAT("AT+CSQ", 2000, false);
  int i = r.indexOf("+CSQ:");
  if (i < 0) return -1;
  return r.substring(i + 5).toInt();
}

// Sends one SMS. The network usually confirms within 5-20 seconds.
bool sendSMS(const char *number, const String &text) {
  sendAT("AT+CMGF=1", 2000, false);
  gsm.print(F("AT+CMGS=\""));
  gsm.print(number);
  gsm.print(F("\"\r"));                     // CR only, so no stray newline lands in the SMS

  if (!waitFor(">", 10000)) {               // the module asks for the text with '>'
    gsm.write((uint8_t)27);                 // ESC: cancel
    Serial.println(F("SMS failed: no '>' prompt from the SIM900A."));
    return false;
  }
  gsm.print(text);
  gsm.write((uint8_t)26);                   // Ctrl+Z: send

  if (waitFor("+CMGS:", 60000)) {           // accepted by the network
    waitFor("OK", 2000);
    Serial.println(F("SMS sent."));
    return true;
  }
  Serial.println(F("SMS failed: check the SIM's balance/plan and the signal."));
  return false;
}

// Sends one AT command and returns the reply (stops early on OK or ERROR)
String sendAT(const char *cmd, unsigned long timeout, bool show) {
  while (gsm.available()) gsm.read();       // drop anything old
  gsm.println(cmd);

  String reply = "";
  unsigned long start = millis();
  while (millis() - start < timeout) {
    while (gsm.available()) reply += (char)gsm.read();
    if (reply.indexOf("OK\r\n") >= 0 || reply.indexOf("ERROR") >= 0) break;
    background();
    delay(1);
  }
  reply.trim();

  if (show) {
    Serial.print(F(">> "));
    Serial.println(cmd);
    if (reply.length() > 0) Serial.println(reply);
    else                    Serial.println(F("(no reply)"));
  }
  return reply;
}

// Waits until the SIM900A sends `token`; false on ERROR or timeout
bool waitFor(const char *token, unsigned long timeout) {
  String buf = "";
  unsigned long start = millis();
  while (millis() - start < timeout) {
    while (gsm.available()) {
      buf += (char)gsm.read();
      if (buf.indexOf(token) >= 0) return true;
    }
    if (buf.indexOf("ERROR") >= 0) {
      smartDelay(200);
      while (gsm.available()) buf += (char)gsm.read();
      buf.trim();
      Serial.println(buf);                  // e.g. +CMS ERROR: 500
      return false;
    }
    background();
    delay(1);
  }
  return false;
}

// True once the SIM is registered (1 = home network, 5 = roaming)
bool isRegistered() {
  String r = sendAT("AT+CREG?", 2000, false);
  int i = r.indexOf("+CREG:");
  if (i < 0) return false;
  int comma = r.indexOf(',', i);
  if (comma < 0) return false;
  char stat = r.charAt(comma + 1);
  return stat == '1' || stat == '5';
}

// Compares the last 10 digits, so "+918807200577" matches "8807200577"
bool sameNumber(const String &a, const String &b) {
  if (a.length() < 10 || b.length() < 10) return false;
  return a.substring(a.length() - 10) == b.substring(b.length() - 10);
}


// ---------------- GPS helpers ----------------

// Reads everything the GPS has sent so far, and finds the GPS by itself:
// it listens on GPIO4, then GPIO5, at 9600 and the other usual speeds,
// until whole NMEA sentences with a correct checksum come in.
void feedGPS() {
  while (gpsSerial.available()) gps.encode(gpsSerial.read());

  uint32_t good = gps.passedChecksum();          // valid sentences so far
  if (good != gpsGoodCount) {
    gpsGoodCount = good;
    gpsLastGood = millis();
  }

  if (gpsFound) {
    if (millis() - gpsLastGood > 10000) {        // nothing valid for 10 s
      gpsFound = false;
      Serial.println(F("\n[GPS] Data stopped (loose wire or no power?). Searching again..."));
      logEvent("GPS data stopped");
      gpsListen(0);
    }
    return;
  }

  if (good - gpsGoodAtStart >= 3) {              // 3 valid sentences: this is the GPS
    gpsFound  = true;
    gpsWarned = false;
    Serial.print(F("\n[GPS] Receiving data on GPIO"));
    Serial.print(gpsPin);
    Serial.print(F(" at "));
    Serial.print(gpsBaud);
    Serial.println(F(" baud."));
    if (gpsPin == GPS_DATA_PIN) {
      Serial.println(F("[GPS] Wiring OK. A fix needs open sky: the first one can take 1-15 minutes."));
    } else {
      Serial.println(F("[GPS] The GPS TX wire is on GPIO5 (TX/RX swapped). It works like this too."));
    }
    String e = "GPS data on GPIO";
    e += gpsPin;
    logEvent(e);
    return;
  }

  if (millis() - gpsTryStart >= 2500) {          // nothing valid yet: next pin/speed
    int next = (gpsTry + 1) % GPS_TRIES;
    if (next == 0 && !gpsWarned) {                // every pin and speed tried once
      gpsWarned = true;
      Serial.println(F("\n[GPS] No data on GPIO4 or GPIO5 at any speed. Check: GPS VCC -> VIN (5 V),"));
      Serial.println(F("[GPS] GND -> GND, GPS TX -> GPIO4, wires pushed in firmly. Still trying..."));
      logEvent("No data from the GPS");
    }
    gpsListen(next);
  }
}

// Starts listening for the GPS on pin/speed number n (0 = GPIO4 at 9600)
void gpsListen(int n) {
  gpsTry  = n;
  gpsPin  = (n % 2 == 0) ? GPS_DATA_PIN : GPS_DATA_PIN_ALT;
  gpsBaud = GPS_BAUDS[n / 2];
  if (gpsStarted) gpsSerial.end();
  gpsSerial.setRxBufferSize(1024);               // room for GPS data while the SIM900A is busy
  gpsSerial.begin(gpsBaud, SERIAL_8N1, gpsPin, -1);   // receive only: nothing is sent to the GPS
  gpsStarted = true;
  gpsTryStart = millis();
  gpsGoodAtStart = gps.passedChecksum();
}

// Like delay(), but keeps the GPS, voice pin, sensors and dashboard running
void smartDelay(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    background();
    delay(1);
  }
}
