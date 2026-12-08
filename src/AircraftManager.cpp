#include "AircraftManager.h"
#include "Airports.h"

constexpr int SCREEN_SIZE = 240;
constexpr int SCREEN_SIZE_DIV_2 = (SCREEN_SIZE / 2);

#include <ArduinoJson.h>

void AircraftManager::Initialise()
{
    // build the rotatable plane icon sprite once: 16bpp, swapped bytes to match
    // the PROGMEM bitmap's byte order, transparent colour key left at 0x0000.
    planeIconSprite.setColorDepth(16);
    planeIconSprite.createSprite(PLANE_ICON_SIZE, PLANE_ICON_SIZE);
    planeIconSprite.setSwapBytes(true);
    planeIconSprite.pushImage(0, 0, PLANE_ICON_SIZE, PLANE_ICON_SIZE, planeUp);
    planeIconSprite.setPivot(PLANE_ICON_SIZE / 2.0f, PLANE_ICON_SIZE / 2.0f);

    // get centre point + radius (vazio = default Anapolis/SBAN)
    const String slat = configServer.GetStoredString("latitude");
    const String slon = configServer.GetStoredString("longitude");
    lat = slat.isEmpty() ? -16.2292 : slat.toDouble();
    lon = slon.isEmpty() ? -48.9643 : slon.toDouble();
    rad = configServer.GetStoredString("radius").toDouble();
    if (!(rad >= RADIUS_MIN && rad <= RADIUS_MAX)) {
        // first boot with empty NVS, or a stale out-of-range value
        if (rad == 0.0) rad = 1.0;
        rad = constrain(rad, RADIUS_MIN, RADIUS_MAX);
    }
    displayRad = rad;
    viewLat = lat;
    viewLon = lon;

    // configuration
    const String renderText = configServer.GetStoredString("infotext");
    const String renderTris = configServer.GetStoredString("triangle");
    if (!renderText.isEmpty()) displayInfoText = renderText == "true" ? true : false;
    if (!renderTris.isEmpty()) displayTriangles = renderTris == "true" ? true : false;

    // cota do fallback OpenSky (400/dia anonimo, 4000/dia autenticado);
    // a fonte principal (adsb.fi) usa intervalo fixo de 15s
    constexpr int MS_PER_DAY = 24 * 60 * 60 * 1000;
    constexpr int ANONYMOUS_TOKENS_PER_DAY = 400;
    constexpr int AUTHED_TOKENS_PER_DAY = 4000;
    constexpr int TOKEN_BUFFER = 3;
    int dailyRequestBudget = ANONYMOUS_TOKENS_PER_DAY - TOKEN_BUFFER; // non-authed tokens minus buffer

    const String token = authHandler.GetValidToken(configServer.GetStoredString("opensky-id"), configServer.GetStoredString("opensky-secret"));
    if (!token.isEmpty())
        dailyRequestBudget = AUTHED_TOKENS_PER_DAY - TOKEN_BUFFER; // authed tokens minus buffer

    fetchInterval = MS_PER_DAY / dailyRequestBudget;
}

void AircraftManager::Update()
{
    unsigned long now = millis();

    // ease the rendered radius toward the target every frame tick so taps
    // feel like a smooth optical zoom instead of a hard jump
    if (fabs(displayRad - rad) > 0.000001) {
        displayRad += (rad - displayRad) * 0.18;
        if (fabs(displayRad - rad) < 0.0005) displayRad = rad;
    }

    // deferred NVS write: many rapid taps => single flash write
    if (radiusDirty && (now - lastZoomChange >= RADIUS_SAVE_DELAY_MS)) {
        prefs.begin("config", false);
        prefs.putString("radius", String(rad, 6));
        prefs.end();
        radiusDirty = false;
        Serial.printf("[ZOOM] radius saved: %.4f deg\n", rad);
    }

    // fonte principal: adsb.fi (limite 1 req/s -> polling a cada 15s)
    if (now - lastAdsbfiFetch >= ADSBFI_INTERVAL_MS) {
        lastAdsbfiFetch = now;
        if (!FetchAdsbfi()) {
            // fallback: OpenSky, respeitando a cota diaria (400 anon / 4000 authed)
            if (now - lastOpenSkyFetch >= fetchInterval) {
                lastOpenSkyFetch = now;
                FetchOpenSky();
            } else {
                Serial.println("[FETCH] adsb.fi falhou e OpenSky em throttle - mantendo alvos");
            }
        }
    }
}

bool AircraftManager::FetchAdsbfi()
{
    // adsb.fi usa raio em milhas nauticas (max 250); 1 grau ~= 60 NM
    const int distNm = constrain((int)(rad * 60.0 + 0.5), 1, 250);
    const String url = "https://opendata.adsb.fi/api/v3/lat/" + String(viewLat, 4) +
        "/lon/" + String(viewLon, 4) + "/dist/" + String(distNm);

    HttpResult result = http.Get(url);
    if (!result.success) {
        Serial.print("[FETCH] adsb.fi falhou: ");
        Serial.println(result.errorMessage);
        return false;
    }

    // so os campos usados (economiza RAM no ESP32)
    JsonDocument filter;
    filter["ac"][0]["hex"] = true;
    filter["ac"][0]["flight"] = true;
    filter["ac"][0]["lat"] = true;
    filter["ac"][0]["lon"] = true;
    filter["ac"][0]["alt_baro"] = true;
    filter["ac"][0]["alt_geom"] = true;
    filter["ac"][0]["gs"] = true;
    filter["ac"][0]["track"] = true;
    filter["ac"][0]["calc_track"] = true;
    filter["ac"][0]["seen_pos"] = true;
    filter["ac"][0]["baro_rate"] = true;
    filter["ac"][0]["squawk"] = true;

    JsonDocument doc;
    DeserializationError derr = deserializeJson(doc, result.response,
        DeserializationOption::Filter(filter));
    if (derr) {
        Serial.printf("[FETCH] adsb.fi JSON erro: %s (resp %u bytes, heap %u)\n",
            derr.c_str(), result.response.length(), ESP.getFreeHeap());
        return false;
    }

    JsonArray arr = doc["ac"];
    if (arr.isNull()) {
        Serial.println("[FETCH] adsb.fi sem campo 'ac' - mantendo alvos");
        return false;
    }

    // adsb.fi entrega alt em pes (ou a string "ground") e velocidade em kt.
    // O modelo interno usa metros e m/s (a predicao assume m/s),
    // entao converte aqui; o display reconverte p/ ft/kt.
    constexpr float FT_TO_M = 0.3048f;
    constexpr float KT_TO_MS = 0.514444f;
    constexpr float FPM_TO_MS = 0.00508f;

    std::vector<Aircraft> aircraft;
    const long tsec = millis() / 1000;
    for (JsonVariant v : arr) {
        JsonObject o = v.as<JsonObject>();
        Aircraft a;
        a.icao24 = o["hex"].isNull() ? "" : o["hex"].as<String>();
        if (a.icao24.isEmpty()) continue;
        String cs = o["flight"].isNull() ? "" : o["flight"].as<String>();
        cs.trim();
        a.callsign = cs.isEmpty() ? a.icao24 : cs;
        a.originCountry = "";
        const float seenPos = o["seen_pos"].isNull() ? 0.0f : o["seen_pos"].as<float>();
        a.lastContact = tsec;
        a.timePosition = tsec - (long)seenPos;
        if (a.timePosition < 0) a.timePosition = 0;
        a.latitude = o["lat"].isNull() ? 0.0f : o["lat"].as<float>();
        a.longitude = o["lon"].isNull() ? 0.0f : o["lon"].as<float>();
        if (a.latitude == 0.0f && a.longitude == 0.0f) continue; // sem posicao valida
        if (o["alt_baro"].is<const char*>()) {
            a.onGround = true; // "ground"
            a.baroAltitude = 0.0f;
        } else {
            a.onGround = false;
            a.baroAltitude = o["alt_baro"].isNull() ? 0.0f : o["alt_baro"].as<float>() * FT_TO_M;
        }
        a.velocity = o["gs"].isNull() ? 0.0f : o["gs"].as<float>() * KT_TO_MS;
        if (o["track"].isNull())
            // alvos MLAT as vezes so tem calc_track
            a.trueTrack = o["calc_track"].isNull() ? 0.0f : o["calc_track"].as<float>();
        else
            a.trueTrack = o["track"].as<float>();
        a.verticalRate = o["baro_rate"].isNull() ? 0.0f : o["baro_rate"].as<float>() * FPM_TO_MS;
        a.geoAltitude = o["alt_geom"].isNull() ? 0.0f : o["alt_geom"].as<float>() * FT_TO_M;
        a.squawk = o["squawk"].isNull() ? "" : o["squawk"].as<String>();
        a.spi = false;
        a.positionSource = 0;
        a.category = 0;
        aircraft.push_back(a);
    }

    Serial.printf("[FETCH] adsb.fi: %u aeronaves (heap %u)\n", aircraft.size(), ESP.getFreeHeap());
    MergeAircraft(aircraft, millis()); // timestamp pos-parse
    return true;
}

bool AircraftManager::FetchOpenSky()
{
    // auth
    const String token = authHandler.GetValidToken(
        configServer.GetStoredString("opensky-id"),
        configServer.GetStoredString("opensky-secret")
    );

    std::vector<std::pair<String, String>> headers = {};
    if (!token.isEmpty()) headers.push_back({ "Authorization", "Bearer " + token });

    // request (bounding box follows the pan so exploring loads new targets)
    HttpResult result = http.Get(
        "https://opensky-network.org/api/states/all",
        {
          {"lamin", String(viewLat - rad)},
          {"lamax", String(viewLat + rad)},
          {"lomin", String(viewLon - rad)},
          {"lomax", String(viewLon + rad)}
        },
        headers
    );

    // If request failed, skip this update (keep old tracks predicting)
    if (!result.success) {
        Serial.print("[FETCH] OpenSky falhou: ");
        Serial.println(result.errorMessage);
        return false;
    }

    // track com filtro: so os 10 campos usados (economiza RAM no ESP32)
    JsonDocument filter;
    for (int idx : {0, 1, 3, 4, 5, 6, 7, 8, 9, 10})
        filter["states"][0][idx] = true;

    JsonDocument doc;
    DeserializationError derr = deserializeJson(doc, result.response,
        DeserializationOption::Filter(filter));
    if (derr) {
        Serial.printf("[FETCH] OpenSky JSON erro: %s (resp %u bytes, heap %u) - mantendo alvos antigos\n",
            derr.c_str(), result.response.length(), ESP.getFreeHeap());
        return false;
    }
    auto aircraft = JsonParser::ParseArray<Aircraft>(doc["states"]);
    Serial.printf("[FETCH] OpenSky (fallback): %u aeronaves (heap %u)\n", aircraft.size(), ESP.getFreeHeap());
    MergeAircraft(aircraft, millis()); // timestamp pos-parse
    return true;
}

void AircraftManager::MergeAircraft(std::vector<Aircraft>& aircraft, unsigned long now)
{
    for (auto& ac : aircraft) {
        auto it = trackedAircraft.find(ac.icao24);
        if (it == trackedAircraft.end())
            trackedAircraft.emplace(ac.icao24, TrackedAircraft{ ac, now });
        else
            it->second.Update(ac, now);
    }

    // remove any planes that disappeared from the feed
    for (auto it = trackedAircraft.begin(); it != trackedAircraft.end(); ) {
        bool aircraftPresent = std::any_of(aircraft.begin(), aircraft.end(), [&](const Aircraft& ac) { return ac.icao24 == it->first; });
        if (!aircraftPresent)
            it = trackedAircraft.erase(it);
        else
            ++it;
    }
}

void AircraftManager::Draw(LGFX_Sprite& backbuffer)
{
    DrawRadarCircles(backbuffer);
    DrawHome(backbuffer);
    DrawAirports(backbuffer);

    for (auto& [icao, tracked] : trackedAircraft) {
        if (tracked.state.onGround) continue;

        tracked.Tick();
        auto [predLat, predLon] = tracked.GetDisplayPosition();
        auto [x, y] = ProjectCoordinateToScreen(predLat, predLon);

        if (displayInfoText)
            DrawAircraftInfo(backbuffer, x, y, tracked);

        if (displayTriangles)
            DrawAircraftIcon(backbuffer, x, y, tracked);
        else
            backbuffer.fillCircle(x, y, 3, lgfx::color888(0, 255, 0));
    }

    // drawn last so aircraft icons never cover the compass labels
    DrawCardinalPoints(backbuffer);
    DrawRangeLabels(backbuffer);
}

void AircraftManager::DrawRadarCircles(LGFX_Sprite& backbuffer) const
{
    constexpr int CENTRE = SCREEN_SIZE_DIV_2 - 1;
    constexpr int OUTER = SCREEN_SIZE_DIV_2 - 1;
    constexpr int RING_THICKNESS = 1; // px, increase for thicker range rings

    auto drawRing = [&](int radius, uint32_t color) {
        const int inner = std::max(0, radius - RING_THICKNESS);
        backbuffer.fillArc(CENTRE, CENTRE, inner, radius, 0, 360, color);
    };

    drawRing(OUTER, lgfx::color888(0, 200, 0));
    drawRing((OUTER / 3) * 2, lgfx::color888(0, 64, 0));
    drawRing(OUTER / 3, lgfx::color888(0, 32, 0));
}

void AircraftManager::DrawCardinalPoints(LGFX_Sprite& backbuffer) const
{
    // ProjectCoordinateToScreen() maps +latitude to -y (up) and +longitude
    // to +x (right) with no rotation, so the display is already north-up:
    // top = true/geographic north, right = east (Leste), bottom = south,
    // left = west (Oeste). No magnetometer/declination correction needed.
    constexpr int CENTRE = SCREEN_SIZE_DIV_2 - 1;

    backbuffer.setTextSize(1);
    backbuffer.setTextColor(lgfx::color888(0, 200, 0));

    // just inside the outer ring so the rings don't clip the glyphs
    backbuffer.drawCentreString("N", CENTRE, 3);
    backbuffer.drawCentreString("S", CENTRE, SCREEN_SIZE - 11);
    backbuffer.drawCentreString("L", SCREEN_SIZE - 9, CENTRE - 4);
    backbuffer.drawCentreString("O", 7, CENTRE - 4);
}

void AircraftManager::DrawRangeLabels(LGFX_Sprite& backbuffer) const
{
    // surprise touch: real km on each ring, placed on the NE diagonal so
    // they never collide with the N/S/L/O labels or the centre dot.
    // 1 deg latitude ~= 111.32 km (good enough for a radar readout).
    constexpr int CENTRE = SCREEN_SIZE_DIV_2 - 1;
    constexpr int OUTER = SCREEN_SIZE_DIV_2 - 1;
    const int rings[3] = { OUTER / 3, (OUTER / 3) * 2, OUTER };
    constexpr float COS45 = 0.7071f;

    backbuffer.setTextSize(1);
    backbuffer.setTextColor(lgfx::color888(0, 110, 0));

    for (int r : rings) {
        const double km = displayRad * 111.32 * r / OUTER;
        String label;
        label += (km < 10.0) ? String(km, 1) : String((int)(km + 0.5));
        label += "km";
        const int lx = (int)(CENTRE + r * COS45) + 3;
        const int ly = (int)(CENTRE - r * COS45) - 4;
        backbuffer.drawString(label, lx, ly);
    }

    // centre dot: view centre (when panned, home is drawn separately)
    backbuffer.fillCircle(CENTRE, CENTRE, 2, lgfx::color888(0, 220, 0));
}

void AircraftManager::DrawAirports(LGFX_Sprite& backbuffer) const
{
    // pins amarelos: so os que caem na vista atual (pan + zoom)
    static constexpr uint32_t YELLOW = lgfx::color888(255, 200, 0);
    backbuffer.setTextSize(1);
    backbuffer.setTextColor(YELLOW);

    for (int i = 0; i < NUM_AIRPORTS; i++) {
        auto [x, y] = ProjectCoordinateToScreen(AIRPORTS[i].lat, AIRPORTS[i].lon);
        // margem 6px: pin pode ficar meio fora sem cortar o texto
        if (x < -6 || x > SCREEN_SIZE + 6 || y < -6 || y > SCREEN_SIZE + 6) continue;
        const int cx = constrain(x, 4, SCREEN_SIZE - 5);
        const int cy = constrain(y, 4, SCREEN_SIZE - 5);
        // pin: losango amarelo
        backbuffer.fillTriangle(cx, cy - 5, cx + 4, cy, cx, cy + 5, YELLOW);
        backbuffer.fillTriangle(cx, cy - 5, cx - 4, cy, cx, cy + 5, YELLOW);
        backbuffer.drawString(AIRPORTS[i].icao, cx + 6, cy - 4);
    }
}

void AircraftManager::DrawHome(LGFX_Sprite& backbuffer) const
{
    // sua antena (lat/lon da config). Quando centralizado coincide com o
    // ponto verde; quando com pan, vira mira branca para achar a volta.
    auto [x, y] = ProjectCoordinateToScreen((float)lat, (float)lon);
    if (x < 0 || x >= SCREEN_SIZE || y < 0 || y >= SCREEN_SIZE) {
        // fora da vista: seta na borda apontando pra casa
        constexpr int CENTRE = SCREEN_SIZE_DIV_2 - 1;
        float dx = (float)(lon - viewLon);
        float dy = (float)(lat - viewLat);
        if (fabsf(dx) < 1e-9 && fabsf(dy) < 1e-9) return;
        float len = sqrtf(dx * dx + dy * dy);
        const int ex = (int)(CENTRE + dx / len * (CENTRE - 8));
        const int ey = (int)(CENTRE - dy / len * (CENTRE - 8));
        backbuffer.fillCircle(ex, ey, 4, lgfx::color888(255, 255, 255));
        backbuffer.drawString("CASA", constrain(ex - 10, 0, SCREEN_SIZE - 26), constrain(ey + 6, 0, SCREEN_SIZE - 10));
        return;
    }
    if (IsPanned()) {
        backbuffer.drawCircle(x, y, 6, lgfx::color888(255, 255, 255));
        backbuffer.drawCircle(x, y, 2, lgfx::color888(255, 255, 255));
        backbuffer.drawString("CASA", x + 8, y - 4);
    }
}

void AircraftManager::PanByPixels(int dxPixels, int dyPixels, int screenSize)
{
    const double r = (displayRad > 0.0) ? displayRad : rad;
    const double degPerPx = (2.0 * r) / screenSize;
    // arrasto natural: conteudo segue o dedo
    viewLon -= dxPixels * degPerPx;
    viewLat += dyPixels * degPerPx;
    // trava anti-perdido: nao deixa ir alem de 3x o raio da casa
    const double maxOff = rad * 3.0 + 0.5;
    viewLat = constrain(viewLat, lat - maxOff, lat + maxOff);
    viewLon = constrain(viewLon, lon - maxOff, lon + maxOff);
}

void AircraftManager::Recenter()
{
    viewLat = lat;
    viewLon = lon;
    RequestRefetch();
    Serial.println("[PAN] recenter -> home");
}

void AircraftManager::SetHome(double newLat, double newLon)
{
    lat = newLat;
    lon = newLon;
    viewLat = lat;
    viewLon = lon;
    prefs.begin("config", false);
    prefs.putString("latitude", String(lat, 6));
    prefs.putString("longitude", String(lon, 6));
    prefs.end();
    RequestRefetch();
    Serial.printf("[HOME] base -> %.4f, %.4f\n", lat, lon);
}

void AircraftManager::PanEnded()
{
    RequestRefetch();
}

void AircraftManager::RequestRefetch()
{
    // zoom/pan forca refetch da fonte principal (adsb.fi, throttle 10s).
    // O fallback OpenSky mantem throttle proprio de 30s p/ nao esgotar
    // a cota diaria (429 trava as atualizacoes por horas).
    const unsigned long now = millis();
    if (now - lastAdsbfiFetch >= ADSBFI_REFETCH_THROTTLE_MS) {
        lastAdsbfiFetch = 0;
        Serial.println("[FETCH] refetch forcado (zoom/pan) via adsb.fi");
    }
    if (now - lastOpenSkyFetch >= 30000) {
        lastOpenSkyFetch = 0;
    }
}

bool AircraftManager::IsPanned() const
{
    return (fabs(viewLat - lat) > 1e-9 || fabs(viewLon - lon) > 1e-9);
}

void AircraftManager::ClampAndApplyRadius(double value)
{
    value = constrain(value, RADIUS_MIN, RADIUS_MAX);
    if (fabs(value - rad) < 0.0000005) return;
    rad = value;
    lastZoomChange = millis();
    radiusDirty = true;
    RequestRefetch();
    Serial.printf("[ZOOM] radius -> %.4f deg (%.1f km)\n", rad, rad * 111.32);
}

void AircraftManager::ZoomIn()
{
    ClampAndApplyRadius(rad / ZOOM_FACTOR);
}

void AircraftManager::ZoomOut()
{
    ClampAndApplyRadius(rad * ZOOM_FACTOR);
}

void AircraftManager::SetRadius(double value)
{
    ClampAndApplyRadius(value);
}

std::pair<int, int> AircraftManager::ProjectCoordinateToScreen(float predLat, float predLon) const
{
    // use the smoothed radius so zooming animates instead of jumping.
    // Pan usa o centro da vista (viewLat/viewLon), nao a casa.
    const double r = (displayRad > 0.0) ? displayRad : rad;
    const float dLon = predLon - (float)viewLon;
    const float dLat = predLat - (float)viewLat;

    const float normLon = (dLon + r) / (2.0f * r);
    const float normLat = (dLat + r) / (2.0f * r);

    const int x = static_cast<int>(normLon * SCREEN_SIZE);
    const int y = static_cast<int>(SCREEN_SIZE - (normLat * SCREEN_SIZE));

    return { x, y };
}

void AircraftManager::DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const
{
    const int lineHeight = tft.fontHeight() + 1;

    // OpenSky entrega velocidade em m/s e altitude em metros;
    // no radar exibe no padrao aviacao: kt e ft.
    const int speedKt = (int)roundf(tracked.state.velocity * 1.94384f);
    const int altFt = (int)roundf(tracked.state.baroAltitude * 3.28084f);

    backbuffer.setTextSize(1);
    backbuffer.setTextColor(lgfx::color888(0, 128, 0));
    backbuffer.drawString(tracked.state.callsign, x + 5, y + 5);
    backbuffer.drawString(String(speedKt) + "kt", x + 5, y + 5 + lineHeight);
    backbuffer.drawString(String(altFt) + "ft", x + 5, y + 5 + lineHeight * 2);
}

void AircraftManager::DrawAircraftIcon(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const
{
    // normalise heading into [0, 360)
    float heading = fmodf(tracked.state.trueTrack, 360.0f);
    if (heading < 0) heading += 360.0f;

    // rotate the single "nose up" icon to the exact heading instead of snapping
    // to 4 cardinal bitmaps. Pivot is centred (set once in Initialise), and the
    // black background stays transparent via PLANE_ICON_TRANSPARENT.
    planeIconSprite.pushRotateZoom(&backbuffer, x, y, heading, 1.0f, 1.0f, PLANE_ICON_TRANSPARENT);
}