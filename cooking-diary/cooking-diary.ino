// ============================================================
// Cooking Diary
// A toaster-shaped gadget that serves a recipe a day.
// ESP32 T-Display pulls recipes from TheMealDB, a joystick
// navigates, and an 8-LED NeoPixel strip shows recipe
// difficulty and doubles as a cooking timer.
// ============================================================

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <Adafruit_NeoPixel.h>

const char* ssid     = "iPhone";       // phone hotspot
const char* password = "ceyda2024";

const int PIN_X = 39, PIN_Y = 32, PIN_SW = 33;  // joystick X, Y, click

#define C_DESK 0xAD52
#define C_WIN  0xCE34
#define C_INK  TFT_BLACK
#define C_PINK 0xE5F9

// --- NeoPixel strip ---
#define LED_PIN 15
#define LED_COUNT 8

TFT_eSPI tft = TFT_eSPI();
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

enum Screen { HOME, MENU, RECIPE, TIMER };
Screen screen = HOME;

const char* menuItems[] = {"Back", "Breakfast", "Lunch", "Dinner", "Timer"};
const int MENU_LEN = 5;
int sel = 1;

#define MAX_MEALS 40
long mealIds[MAX_MEALS];
int mealCount = 0;
int mealIndex = 0;

#define MAX_LINES 100
String lines[MAX_LINES];
int lineCount = 0;
int scrollLine = 0;
String curDiff = "";

enum TimerState { T_SET, T_RUN, T_DONE };
TimerState tstate = T_SET;
int timerMinutes = 5;
unsigned long timerEndMs = 0, timerTotalMs = 0, lastFlash = 0;
int lastShownSec = -1;
bool flashOn = false;

bool xActive = false, yActive = false;  // so one push counts once
bool swWasDown = false;

void setup() {
  Serial.begin(115200);
  tft.init();
  tft.setRotation(3);          // flipped board; use 1 if you didn't flip it
  strip.begin();
  strip.setBrightness(40);
  pinMode(PIN_SW, INPUT_PULLUP);
  connectWiFi();
  drawHome();
}

void loop() {
  int x = analogRead(PIN_X);
  int y = analogRead(PIN_Y);
  bool swDown = (digitalRead(PIN_SW) == LOW);

  // Up/down moves the menu selection
  if (screen == MENU) {
    if (y < 1000 && !yActive)      { yActive = true; moveSel(-1); }
    else if (y > 3000 && !yActive) { yActive = true; moveSel(1); }
    else if (y > 1300 && y < 2700) { yActive = false; }   // middle zone, ready for next push
  }
  // On a recipe: left/right changes recipe, up/down scrolls the text
  else if (screen == RECIPE) {
    if (x < 1000 && !xActive)      { xActive = true; stepMeal(-1); }
    else if (x > 3000 && !xActive) { xActive = true; stepMeal(1); }
    else if (x > 1300 && x < 2700) { xActive = false; }

    if (y < 1000 && !yActive)      { yActive = true; scroll(-1); }
    else if (y > 3000 && !yActive) { yActive = true; scroll(1); }
    else if (y > 1300 && y < 2700) { yActive = false; }
  }
  else if (screen == TIMER) {
    if (tstate == T_SET) {
      if (y < 1000 && !yActive)      { yActive = true; if (timerMinutes < 16) { timerMinutes++; drawTimerSet(); } }
      else if (y > 3000 && !yActive) { yActive = true; if (timerMinutes > 1)  { timerMinutes--; drawTimerSet(); } }
      else if (y > 1300 && y < 2700) { yActive = false; }
    }
    else if (tstate == T_RUN) {
      long remainMs = (long)(timerEndMs - millis());
      if (remainMs <= 0) { tstate = T_DONE; drawTimerDone(); }
      else {
        timerLeds((float)remainMs / timerTotalMs);
        int totalSec = (remainMs + 999) / 1000;
        if (totalSec != lastShownSec) { lastShownSec = totalSec; drawTimerRun(totalSec); }  // redraw clock once a second
      }
    }
    else {
      if (millis() - lastFlash > 400) { lastFlash = millis(); flashOn = !flashOn; setLeds(flashOn ? 255 : 0, 0, 0); }  // blink when done
    }
  }

  if (swDown && !swWasDown) { swWasDown = true; handlePress(); }  // act on the press only
  else if (!swDown && swWasDown) { swWasDown = false; }

  delay(20);
}

// Move the menu highlight, wrapping around the ends
void moveSel(int d) { sel = (sel + d + MENU_LEN) % MENU_LEN; drawMenu(); }

void stepMeal(int d) {
  if (mealCount == 0) return;
  mealIndex = (mealIndex + d + mealCount) % mealCount;
  showMeal();
}

// Scroll the recipe text, clamped so it never runs past the ends
void scroll(int d) {
  int maxScroll = lineCount - 4; if (maxScroll < 0) maxScroll = 0;
  scrollLine += d;
  if (scrollLine < 0) scrollLine = 0;
  if (scrollLine > maxScroll) scrollLine = maxScroll;
  renderRecipe();
}

// Map a menu slot to a TheMealDB category
String catFor(int s) {
  if (s == 1) return "Breakfast";
  if (s == 2) return "Pasta";
  return "Beef";
}

// Handle a button press based on which screen we are on
void handlePress() {
  if (screen == HOME) { screen = MENU; sel = 1; drawMenu(); }
  else if (screen == MENU) {
    if (sel == 0)      { screen = HOME; drawHome(); }
    else if (sel == 4) { screen = TIMER; tstate = T_SET; drawTimerSet(); }
    else               { screen = RECIPE; loadCategory(catFor(sel)); }
  }
  else if (screen == RECIPE) { screen = MENU; drawMenu(); }
  else if (screen == TIMER) {
    if (tstate == T_SET) {
      tstate = T_RUN; // start the countdown
      timerTotalMs = (unsigned long)timerMinutes * 60000UL;
      timerEndMs = millis() + timerTotalMs;
      lastShownSec = -1;
    } else {
      tstate = T_SET; screen = MENU; drawMenu();
    }
  }
}

void connectWiFi() {
  drawWindow("", false);
  tft.setTextColor(C_INK, C_WIN); tft.setTextSize(1);
  tft.setCursor(70, 64); tft.print("Connecting...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(300); Serial.print("."); }
}

// Get every recipe in a category and keep their ids
void loadCategory(String cat) {
  drawMsg("Loading...");
  mealCount = 0; mealIndex = 0;
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  http.begin(client, "https://www.themealdb.com/api/json/v1/1/filter.php?c=" + cat);
  if (http.GET() == 200) {
    String payload = http.getString();
    JsonDocument filter;
    filter["meals"][0]["idMeal"] = true;   // keep only the ids
    JsonDocument doc;
    deserializeJson(doc, payload, DeserializationOption::Filter(filter));
    for (JsonObject m : doc["meals"].as<JsonArray>()) {
      if (mealCount >= MAX_MEALS) break;
      mealIds[mealCount++] = atol(m["idMeal"]);
    }
  }
  http.end();
  if (mealCount > 0) showMeal();
  else drawMsg("No meals");
}

// Look up one full recipe by ID
void showMeal() {
  drawMsg("Loading...");
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  http.begin(client, "https://www.themealdb.com/api/json/v1/1/lookup.php?i=" + String(mealIds[mealIndex]));
  if (http.GET() == 200) {
    String payload = http.getString();
    // Filter down to the fields
    JsonDocument filter;
    filter["meals"][0]["strMeal"] = true;
    filter["meals"][0]["strInstructions"] = true;
    char key[16];
    for (int i = 1; i <= 20; i++) {
      sprintf(key, "strIngredient%d", i); filter["meals"][0][key] = true;
      sprintf(key, "strMeasure%d", i);    filter["meals"][0][key] = true;
    }
    JsonDocument doc;
    deserializeJson(doc, payload, DeserializationOption::Filter(filter));

    const char* name  = doc["meals"][0]["strMeal"];
    const char* instr = doc["meals"][0]["strInstructions"];

    String body = String(name) + "\n\nINGREDIENTS\n";
    int ing = 0;   // count ingredients for difficulty
    for (int i = 1; i <= 20; i++) {
      sprintf(key, "strIngredient%d", i); const char* s = doc["meals"][0][key];
      sprintf(key, "strMeasure%d", i);    const char* m = doc["meals"][0][key];
      if (s && strlen(s) > 0) {
        ing++;
        body += "- ";
        if (m && strlen(m) > 0) { body += m; body += " "; }
        body += s; body += "\n";
      }
    }
    body += "\nINSTRUCTIONS\n";
    if (instr) body += instr;
    body.replace("\r", "");

    // Difficulty by ingredient count -> label and LED color
    curDiff = ing <= 6 ? "Easy" : ing <= 10 ? "Medium" : "Hard";
    if (ing <= 6)       setLeds(0, 255, 0);    // green
    else if (ing <= 10) setLeds(255, 170, 0);  // yellow
    else                setLeds(255, 0, 0);     // red

    wrapIntoLines(body, 17);
    scrollLine = 0;
    renderRecipe();
  } else drawMsg("error");
  http.end();
}

void renderRecipe() {
  drawWindow("Recipe", false);
  tft.setTextColor(C_INK, C_WIN); tft.setTextSize(2);
  int y = 34;
  for (int k = 0; k < 4; k++) {   // 4 lines fit at a time
    int idx = scrollLine + k;
    if (idx >= lineCount) break;
    tft.setCursor(12, y); tft.print(lines[idx]);
    y += 18;
  }
  tft.drawFastHLine(8, 108, 224, C_INK);
  tft.setTextSize(1); tft.setTextColor(C_INK, C_WIN);
  char info[32]; sprintf(info, "%d/%d  %s", mealIndex + 1, mealCount, curDiff.c_str());
  tft.setCursor(14, 114); tft.print(info);
  tft.setCursor(182, 114); tft.print("<>  ^v");
}

// Word-wrap a string into `lines[]`, breaking on spaces
void wrapIntoLines(const String& s, int maxChars) {
  lineCount = 0;
  int i = 0, len = s.length();
  while (i < len && lineCount < MAX_LINES) {
    int segEnd = s.indexOf('\n', i);
    if (segEnd == -1) segEnd = len;
    if (i == segEnd) { lines[lineCount++] = ""; i = segEnd + 1; continue; }
    int j = i;
    while (j < segEnd && lineCount < MAX_LINES) {
      int end = j + maxChars;
      if (end >= segEnd) end = segEnd;
      else { int b = end; while (b > j && s[b] != ' ') b--; if (b > j) end = b; }  // back up to a space
      lines[lineCount++] = s.substring(j, end);
      j = (end < segEnd && s[end] == ' ') ? end + 1 : end;
    }
    i = segEnd + 1;
  }
}

void drawHome() {
  drawWindow("", false);
  tft.fillRect(16, 34, 208, 58, C_PINK);
  tft.drawRect(16, 34, 208, 58, C_INK);
  tft.setTextColor(C_INK, C_PINK); tft.setTextSize(3);
  tft.setCursor((240 - 7 * 18) / 2, 40); tft.print("Cooking"); // centered
  tft.setCursor((240 - 5 * 18) / 2, 66); tft.print("Diary");
  int bx = 52, by = 98, bw = 136, bh = 26;
  tft.fillRect(bx, by, bw, bh, C_INK);
  tft.drawRect(bx + 2, by + 2, bw - 4, bh - 4, C_WIN);
  tft.setTextColor(C_WIN, C_INK); tft.setTextSize(2);
  tft.setCursor(bx + (bw - 5 * 12) / 2, by + (bh - 16) / 2); tft.print("PRESS");
  setLeds(255, 60, 120);  // idle pink
}

void drawMenu() {
  drawWindow("Menu", sel == 0);
  tft.setTextSize(2);
  int y = 38;
  for (int i = 1; i < MENU_LEN; i++) {
    bool on = (i == sel);
    if (on) { tft.fillRect(12, y - 3, 216, 20, C_INK); tft.setTextColor(C_WIN, C_INK); }  // highlight = inverted
    else    { tft.setTextColor(C_INK, C_WIN); }
    tft.setCursor(20, y); tft.print(menuItems[i]);
    y += 22;
  }
  setLeds(255, 60, 120);
}

void drawMsg(const char* m) {
  drawWindow("", false);
  tft.setTextColor(C_INK, C_WIN); tft.setTextSize(1);
  int tw = strlen(m) * 6;
  tft.setCursor((240 - tw) / 2, 64); tft.print(m);
}

void drawTimerSet() {
  drawWindow("Timer", false);
  tft.setTextColor(C_INK, C_WIN); tft.setTextSize(1);
  tft.setCursor(38, 40); tft.print("Set minutes  (up/down)");
  tft.setTextSize(4);
  char t[8]; sprintf(t, "%d", timerMinutes);
  int tw = strlen(t) * 24;
  tft.setCursor((240 - tw) / 2, 58); tft.print(t);
  tft.setTextSize(1);
  tft.setCursor(70, 112); tft.print("press to start");
  setLeds(255, 60, 120);
}

void drawTimerRun(int totalSec) {
  int mm = totalSec / 60, ss = totalSec % 60;
  drawWindow("Cooking", false);
  tft.setTextColor(C_INK, C_WIN); tft.setTextSize(4);
  char t[8]; sprintf(t, "%d:%02d", mm, ss);
  int tw = strlen(t) * 24;
  tft.setCursor((240 - tw) / 2, 50); tft.print(t);
  tft.setTextSize(1);
  tft.setCursor(68, 112); tft.print("press to stop");
}

void drawTimerDone() {
  drawWindow("Done", false);
  tft.setTextColor(C_INK, C_WIN); tft.setTextSize(3);
  tft.setCursor(78, 52); tft.print("DONE");
  tft.setTextSize(1);
  tft.setCursor(70, 112); tft.print("press to exit");
}

// Light the strip in proportion to time left, green -> yellow -> red
void timerLeds(float frac) {
  int lit = (int)ceil(frac * LED_COUNT);
  uint8_t r, g, b;
  if (frac > 0.5)      { r = 0;   g = 255; b = 0; }
  else if (frac > 0.2) { r = 255; g = 170; b = 0; }
  else                 { r = 255; g = 0;   b = 0; }
  for (int i = 0; i < LED_COUNT; i++)
    strip.setPixelColor(i, i < lit ? strip.Color(r, g, b) : 0);
  strip.show();
}

// Retro Mac-style window: frame, striped title bar, close box, title
void drawWindow(const char* title, bool backSel) {
  tft.fillScreen(C_DESK);
  tft.fillRect(6, 6, 228, 123, C_WIN);
  tft.drawRect(6, 6, 228, 123, C_INK);
  tft.drawRect(8, 8, 224, 119, C_INK);
  for (int yy = 12; yy <= 24; yy += 3) tft.drawFastHLine(26, yy, 190, C_INK);  // title-bar stripes
  tft.fillRect(12, 12, 12, 12, backSel ? C_INK : C_WIN);   // close box (filled = selected)
  tft.drawRect(12, 12, 12, 12, C_INK);
  if (title[0]) {
    int tw = strlen(title) * 6 + 10;
    int tx = (240 - tw) / 2;
    tft.fillRect(tx, 11, tw, 13, C_WIN);
    tft.setTextSize(1); tft.setTextColor(C_INK, C_WIN);
    tft.setCursor(tx + 5, 14); tft.print(title);
  }
  tft.drawFastHLine(8, 28, 224, C_INK);
}

void setLeds(uint8_t r, uint8_t g, uint8_t b) {
  for (int i = 0; i < LED_COUNT; i++) strip.setPixelColor(i, strip.Color(r, g, b));
  strip.show();
}
