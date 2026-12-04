#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <Preferences.h>

#include "LGFX.h"
#include "WiFiManagerHelpers.h"
#include "ConfigurationWebServer.h"
#include "HttpRequestManager.h"
#include "OpenSkyAuthTokenHandler.h"
#include "AircraftManager.h"
#include "DrawHelpers.h"
#include "models/Aircraft.h"
#include "models/TrackedAircraft.h"

constexpr int SCREEN_SIZE = 240;
constexpr int SCREEN_SIZE_DIV_2 = (SCREEN_SIZE / 2);

LGFX tft;
LGFX_Sprite backbuffer(&tft);

WiFiManager wm;
ConfigurationWebServer configServer;
HttpRequestManager http;
OpenSkyAuthTokenHandler authHandler(http);

AircraftManager aircraftManager(configServer, authHandler, http, tft);

// ---- zoom + home touch UI (bottom bar, outside the 240x240 radar sprite) ----
// layout: [HOME] a esquerda, [-][+] a direita, raio no meio
int zoomBarY = 0;
int btnHomeX = 0, btnMinusX = 0, btnPlusX = 0;
int radarX0 = 0;
constexpr int RADAR_Y0 = 34;
constexpr int BTN_W = 48;
constexpr int BTN_H = 26;
unsigned long lastTouchMs = 0;
unsigned long touchRepeatMs = 0;
int heldButton = 0; // -1 = minus, +1 = plus, 0 = none
double lastShownRadius = -1.0;
bool lastShownPanned = false;
// drag state
bool radarDragging = false;
int lastDragX = 0, lastDragY = 0;
bool dragMoved = false;

void drawZoomButton(int x, int y, const char* label, bool pressed)
{
  const uint32_t bg = pressed ? lgfx::color888(0, 120, 0) : lgfx::color888(0, 0, 0);
  const uint32_t fg = pressed ? lgfx::color888(0, 0, 0) : lgfx::color888(0, 200, 0);
  tft.fillRoundRect(x, y, BTN_W, BTN_H, 6, bg);
  tft.drawRoundRect(x, y, BTN_W, BTN_H, 6, lgfx::color888(0, 200, 0));
  tft.setTextSize(2);
  tft.setTextColor(fg, bg);
  tft.drawCentreString(label, x + BTN_W / 2, y + 5);
  tft.setTextColor(lgfx::color888(0, 255, 0));
}

void drawZoomChrome(bool pressedMinus = false, bool pressedPlus = false, bool pressedHome = false)
{
  drawZoomButton(btnHomeX, zoomBarY, "H", pressedHome);
  drawZoomButton(btnMinusX, zoomBarY, "-", pressedMinus);
  drawZoomButton(btnPlusX, zoomBarY, "+", pressedPlus);
}

void drawZoomValue(bool force = false)
{
  const double r = aircraftManager.GetDisplayRadius();
  const bool panned = aircraftManager.IsPanned();
  if (!force && fabs(r - lastShownRadius) < 0.0005 && panned == lastShownPanned) return;
  lastShownRadius = r;
  lastShownPanned = panned;

  // clear centre slot between HOME and - (raio fica no meio)
  const int cx0 = btnHomeX + BTN_W + 2;
  const int cx1 = btnMinusX - 2;
  tft.fillRect(cx0, zoomBarY, cx1 - cx0, BTN_H, lgfx::color888(0, 0, 0));

  const float km = (float)(r * 111.32);
  char line1[16], line2[16];
  snprintf(line1, sizeof(line1), "%.3f deg", r);
  if (panned) snprintf(line2, sizeof(line2), "PAN!tocar volta");
  else if (km < 10.0f) snprintf(line2, sizeof(line2), "~%.1f km", km);
  else snprintf(line2, sizeof(line2), "~%d km", (int)(km + 0.5f));

  tft.setTextSize(1);
  tft.setTextColor(lgfx::color888(0, 200, 0), lgfx::color888(0, 0, 0));
  tft.drawCentreString(line1, (cx0 + cx1) / 2, zoomBarY + 3);
  // amarelo quando deslocado = pista visual de que esta fora de casa
  tft.setTextColor(panned ? lgfx::color888(255, 200, 0) : lgfx::color888(0, 200, 0),
                   lgfx::color888(0, 0, 0));
  tft.drawCentreString(line2, (cx0 + cx1) / 2, zoomBarY + 13);
}

void handleZoomTouch()
{
  uint16_t tx, ty;
  const bool pressed = tft.getTouch(&tx, &ty) > 0;
  const unsigned long now = millis();

  if (!pressed) {
    if (heldButton != 0) {
      heldButton = 0;
      drawZoomChrome(false, false, false); // release visual
      drawZoomValue(true);
    }
    if (radarDragging) {
      radarDragging = false;
      if (dragMoved) {
        dragMoved = false;
        aircraftManager.PanEnded();
        drawZoomValue(true);
      }
    }
    return;
  }

  // debug sempre ativo: abra o Serial Monitor (115200) e toque na tela.
  static unsigned long lastDbg = 0;
  if (now - lastDbg > 500) {
    lastDbg = now;
    Serial.printf("[TOUCH] x=%d y=%d pan=%.4f,%.4f\n",
      tx, ty, aircraftManager.GetViewLat(), aircraftManager.GetViewLon());
  }

  // 1) botoes HOME/-/+ : casa e zoom (zoom com auto-repeat)
  const bool inHome =
      tx >= (uint16_t)btnHomeX && tx < (uint16_t)(btnHomeX + BTN_W) &&
      ty >= (uint16_t)zoomBarY && ty < (uint16_t)(zoomBarY + BTN_H);

  if (inHome) {
    radarDragging = false;
    heldButton = 0;
    if (now - lastTouchMs < 250) return; // debounce
    lastTouchMs = now;
    if (aircraftManager.IsPanned()) {
      aircraftManager.Recenter();
      drawZoomChrome(false, false, true);
      delay(120);
      drawZoomChrome(false, false, false);
      drawZoomValue(true);
    } else {
      drawZoomChrome(false, false, true);
      delay(120);
      drawZoomChrome(false, false, false);
    }
    return;
  }

  int btn = 0;
  if (tx >= (uint16_t)btnMinusX && tx < (uint16_t)(btnMinusX + BTN_W) &&
      ty >= (uint16_t)zoomBarY && ty < (uint16_t)(zoomBarY + BTN_H)) btn = -1;
  else if (tx >= (uint16_t)btnPlusX && tx < (uint16_t)(btnPlusX + BTN_W) &&
           ty >= (uint16_t)zoomBarY && ty < (uint16_t)(zoomBarY + BTN_H)) btn = 1;

  if (btn != 0) {
    radarDragging = false;
    // debounce first tap + auto-repeat while held (500ms delay, then 180ms)
    if (btn != heldButton) {
      if (now - lastTouchMs < 250) return; // debounce
      heldButton = btn;
      lastTouchMs = now;
      touchRepeatMs = now;
    } else {
      if (now - touchRepeatMs < 500) return;      // initial hold delay
      if (now - lastTouchMs < 180) return;        // repeat rate
      lastTouchMs = now;
    }

    if (btn < 0) aircraftManager.ZoomOut();
    else aircraftManager.ZoomIn();

    drawZoomChrome(btn < 0, btn > 0, false);
    drawZoomValue(true);
    return;
  }
  heldButton = 0;

  // 2) centro da barra: volta pra casa (atalho, alem do botao H)
  {
    const int cx0 = btnHomeX + BTN_W + 2;
    const int cx1 = btnMinusX - 2;
    if (tx >= cx0 && tx < cx1 && ty >= zoomBarY && ty < zoomBarY + BTN_H) {
      radarDragging = false;
      if (aircraftManager.IsPanned()) {
        aircraftManager.Recenter();
        drawZoomValue(true);
      }
      return;
    }
  }

  // 3) arrasto no radar: pan livre
  {
    const int rx0 = radarX0;
    const int ry0 = RADAR_Y0;
    const bool inRadar = (tx >= rx0 && tx < rx0 + SCREEN_SIZE &&
                          ty >= ry0 && ty < ry0 + SCREEN_SIZE);
    if (!inRadar) { radarDragging = false; return; }

    if (!radarDragging) {
      radarDragging = true;
      dragMoved = false;
      lastDragX = tx;
      lastDragY = ty;
      return;
    }
    const int dx = (int)tx - lastDragX;
    const int dy = (int)ty - lastDragY;
    if (abs(dx) + abs(dy) < 2) return; // filtro de tremor do resistivo
    lastDragX = tx;
    lastDragY = ty;
    dragMoved = true;
    aircraftManager.PanByPixels(dx, dy, SCREEN_SIZE);
    drawZoomValue(false);
  }
}

void calibrateTouchIfNeeded()
{
  // BOOT (GPIO0) segurado na hora de ligar = forca recalibrar.
  // Na CYD o botao BOOT fica atras/ao lado do USB.
  pinMode(0, INPUT_PULLUP);
  const bool bootHeld = (digitalRead(0) == LOW);

  Preferences tp;
  tp.begin("touch", false);
  uint16_t cal[8] = {0};
  size_t n = tp.getBytes("calib", cal, sizeof(cal));
  bool has = (n == sizeof(cal));
  if (has) {
    bool allZero = true;
    for (auto v : cal) if (v != 0) allZero = false;
    if (allZero) has = false;
  }

  if (has && !bootHeld) {
    tft.setTouchCalibrate(cal);
    tp.end();
    Serial.println("[TOUCH] calibracao carregada da NVS");
    Serial.printf("[TOUCH] cal=%d,%d,%d,%d,%d,%d,%d,%d\n",
      cal[0], cal[1], cal[2], cal[3], cal[4], cal[5], cal[6], cal[7]);
    return;
  }
  tp.end();

  // interativa: 4 setas nos cantos. Toque com a pontinha do dedo/caneta.
  // ANTI-TRAVA: sem toque em 8s, pula e liga normal (web abre). A calibracao
  // pode ser feita depois segurando BOOT ao ligar.
  tft.fillScreen(lgfx::color888(0, 0, 0));
  tft.setTextSize(2);
  tft.setTextColor(lgfx::color888(0, 255, 0));
  tft.drawCentreString("CALIBRAR TOUCH", tft.width() / 2, tft.height() / 2 - 40);
  tft.setTextSize(1);
  tft.setTextColor(lgfx::color888(0, 200, 0));
  if (bootHeld) {
    tft.drawCentreString("recalibrando (BOOT)...", tft.width() / 2, tft.height() / 2 - 16);
    tft.drawCentreString("Toque na ponta das 4 setas", tft.width() / 2, tft.height() / 2);
  } else {
    tft.drawCentreString("Toque p/ calibrar", tft.width() / 2, tft.height() / 2 - 16);
    tft.drawCentreString("ou aguarde 8s p/ pular", tft.width() / 2, tft.height() / 2);
  }

  if (!bootHeld) {
    Serial.println("[TOUCH] aguardando toque 8s (ou boot sem calibrar)...");
    const unsigned long t0 = millis();
    bool touched = false;
    while (millis() - t0 < 8000) {
      uint16_t tx, ty;
      if (tft.getTouch(&tx, &ty) > 0) { touched = true; break; }
      delay(50);
    }
    if (!touched) {
      Serial.println("[TOUCH] sem toque - boot sem calibrar (web abre normal)");
      tft.fillScreen(lgfx::color888(0, 0, 0));
      return;
    }
    // consome o toque inicial para nao contaminar a calibracao
    delay(400);
  } else {
    delay(1200);
  }

  uint16_t newCal[8] = {0};
  tft.calibrateTouch(newCal, lgfx::color888(0, 255, 0), lgfx::color888(0, 0, 0),
                     std::max(tft.width(), tft.height()) >> 3);

  tp.begin("touch", false);
  tp.putBytes("calib", newCal, sizeof(newCal));
  tp.end();
  Serial.printf("[TOUCH] nova calibracao salva: %d,%d,%d,%d,%d,%d,%d,%d\n",
    newCal[0], newCal[1], newCal[2], newCal[3], newCal[4], newCal[5], newCal[6], newCal[7]);

  tft.fillScreen(lgfx::color888(0, 0, 0));
  tft.setTextSize(2);
  tft.setTextColor(lgfx::color888(0, 255, 0));
  tft.drawCentreString("OK!", tft.width() / 2, tft.height() / 2 - 10);
  tft.setTextSize(1);
  tft.drawCentreString("toque nos botoes + / -", tft.width() / 2, tft.height() / 2 + 16);
  tft.drawCentreString("para testar", tft.width() / 2, tft.height() / 2 + 28);
  delay(1500);
}

void setup()
{
  Serial.begin(115200);
  // delay(1000); // avoids immediate serial output being cut off - uncomment if needed

  // initialise LGFX + screen (modo comprovado: rotation 2)
  tft.init();
  tft.setRotation(2);
  Serial.printf("[DISP] w=%d h=%d\n", tft.width(), tft.height());

  calibrateTouchIfNeeded();

  backbuffer.setColorDepth(8);
  backbuffer.createSprite(SCREEN_SIZE, SCREEN_SIZE);

  // establish WiFi connection
  tft.fillScreen(lgfx::color888(0, 0, 0));
  tft.setTextColor(lgfx::color888(0, 255, 0));
  tft.drawCentreString("Connecting to WiFi...", tft.width() / 2, tft.height() / 2);

  WiFiManagerHelpers::ConfigureWiFiManager(wm, tft);
  wm.autoConnect(WiFiManagerHelpers::WiFiManagerName);

  // begin background server for configuration
  // (DEPOIS do WiFi: server.begin/mDNS com a rede desligada derruba a placa
  //  em boot-loop com "Invalid mbox")
  configServer.Initialise();

  // initialise aircraft manager
  aircraftManager.Initialise();

  // zoom bar lives between radar bottom (yOffset 34 + 240) and credit line
  // layout: [H] esquerda | raio no meio | [-][+] direita
  constexpr int yOffsetStatic = 34;
  radarX0 = (tft.width() - SCREEN_SIZE) / 2;
  zoomBarY = yOffsetStatic + SCREEN_SIZE + 4;
  // keep the bar clear of the credit line on small displays
  if (zoomBarY + BTN_H > tft.height() - 16) zoomBarY = tft.height() - 16 - BTN_H;
  btnHomeX = 8;
  btnPlusX = tft.width() - 8 - BTN_W;
  btnMinusX = btnPlusX - 6 - BTN_W;

  // static chrome: drawn once, the radar square repaints on top of it each frame
  tft.fillScreen(lgfx::color888(0, 0, 0));
  tft.setTextColor(lgfx::color888(0, 255, 0));
  tft.setTextSize(2);
  tft.drawCentreString("Voo Radar", tft.width() / 2, 8);
  tft.setTextColor(lgfx::color888(0, 120, 0));
  tft.setTextSize(1);
  tft.drawCentreString("Lauro Rafael", tft.width() / 2, tft.height() - 14);
  drawZoomChrome(false, false, false);
  drawZoomValue(true);
}

void renderRadarFrame()
{
  backbuffer.fillScreen(lgfx::color888(0, 0, 0));

  String renderScanlines = configServer.GetStoredString("scanline");
  if (renderScanlines.isEmpty() || renderScanlines == "true") {
    // velocidade da varredura: 1.0 = normal (~19s/volta), 2.0 = dobro, 0.5 = metade.
    // Vem da web (scanspeed, com ponto), clamp 0.1-5.0. Vale apos Salvar.
    double scanSpeed = configServer.GetStoredString("scanspeed").toDouble();
    if (!(scanSpeed >= 0.1 && scanSpeed <= 5.0)) scanSpeed = 1.0;
    const float angle = (millis() / 1000.0f) * (1.0f / 3.0f) * (float)scanSpeed;
    DrawScanLines(backbuffer,
      SCREEN_SIZE_DIV_2 - 1,
      SCREEN_SIZE_DIV_2 - 1,
      SCREEN_SIZE_DIV_2 - 1 + (std::cos(angle) * SCREEN_SIZE_DIV_2),
      SCREEN_SIZE_DIV_2 - 1 + (std::sin(angle) * SCREEN_SIZE_DIV_2),
      20, 128, 5, 1, SCREEN_SIZE_DIV_2 - 1 // last arg clamps the trail to the outer ring's radius
    );
  }

  aircraftManager.Draw(backbuffer);
}

void loop()
{
  aircraftManager.Update();
  handleZoomTouch();

  // draw cycle
  renderRadarFrame();

  // radar square is centred horizontally; sits below the title (Voo Radar / Credit
  // text are drawn once in setup() and live outside this sprite, so they aren't overwritten)
  const int xOffset = (tft.width() - SCREEN_SIZE) / 2;
  const int yOffset = 34;
  backbuffer.pushSprite(xOffset, yOffset);

  // live radius readout follows the smooth zoom animation
  drawZoomValue(false);
}

