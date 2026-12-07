#include "ConfigurationWebServer.h"
#include <ESPmDNS.h>

// HTML stored in flash
// %PLACEHOLDER% tokens are substituted at serve time by the template processor
static const char CONFIG_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="pt-BR">
    <head>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1">
        <title>Configuração - Voo Radar</title>
        <script src="https://cdn.jsdelivr.net/npm/@tailwindcss/browser@4.3.0"></script>
    </head>
    <body class="font-mono bg-gray-900 text-green-500 min-h-screen p-4 sm:p-0 text-md sm:text-sm">
        <fieldset class="border border-green-500 rounded-lg p-5 w-full max-w-2xl mx-auto sm:m-10 shadow-lg">
            <legend class="px-2 font-bold">Configuração - Voo Radar</legend>

            <form id="cfg" action="/save" method="POST" class="flex flex-col gap-4 sm:gap-2">

                <div class="flex flex-col sm:flex-row gap-4 sm:gap-5">
                    <label class="flex flex-col sm:flex-row gap-2 flex-1">
                        <span>Latitude:</span>
                        <input
                            name="latitude"
                            id="latInput"
                            type="number"
                            min="-90"
                            step="0.000001"
                            max="90"
                            value='%LATITUDE%'
                            class="border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                    </label>

                    <label class="flex flex-col sm:flex-row gap-2 flex-1">
                        <span>Longitude:</span>
                        <input
                            name="longitude"
                            id="lonInput"
                            type="number"
                            min="-180"
                            step="0.000001"
                            max="180"
                            value='%LONGITUDE%'
                            class="border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                    </label>
                </div>

                <div class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                    <span>Aeroporto base:</span>
                    <select
                        id="airportPreset"
                        name="airport"
                        class="border border-green-500 bg-gray-900 w-full sm:w-auto px-3 py-2 text-lg sm:text-base sm:px-2 sm:py-1">
                        <option value="SBAN">SBAN - Anapolis (default)</option>
                        <option value="SBGR">SBGR - Guarulhos</option>
                        <option value="SBGO">SBGO - Goiania</option>
                        <option value="SBBR">SBBR - Brasilia</option>
                        <option value="custom">Personalizado (manual)</option>
                    </select>
                </div>

                <div class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                    <span>Raio (Zoom) (in &deg;):</span>
                    <div class="flex flex-1 gap-2 items-stretch w-full">
                        <button type="button" id="zoomOut" title="Diminuir zoom (ver mais area)"
                            class="border border-green-500 px-4 py-2 text-xl leading-none hover:bg-green-500 hover:text-black">-</button>
                        <input
                            id="radiusInput"
                            name="radius"
                            type="text"
                            inputmode="decimal"
                            lang="en"
                            pattern="[0-9]+([.][0-9]+)?"
                            placeholder="1.000"
                            autocomplete="off"
                            autocorrect="off"
                            spellcheck="false"
                            title="Use ponto como separador decimal, ex: 1.250"
                            value='%RADIUS%'
                            class="flex-1 border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                        <button type="button" id="zoomIn" title="Aumentar zoom (ver menos area)"
                            class="border border-green-500 px-4 py-2 text-xl leading-none hover:bg-green-500 hover:text-black">+</button>
                    </div>
                </div>
                <div id="radiusHint" class="text-xs opacity-80 -mt-2"></div>

                <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                    <span>OpenSkyAPI Client ID:</span>
                    <input
                        name="opensky-id"
                        value='%OPENSKY_ID%'
                        class="flex-1 border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                </label>

                <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                    <span>OpenSkyAPI Client Secret:</span>
                    <input
                        name="opensky-secret"
                        value='%OPENSKY_SECRET%'
                        class="flex-1 border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                </label>

                <div class="flex flex-wrap items-center gap-x-6 gap-y-3 py-1">
                    <label class="flex flex-row items-center gap-2 whitespace-nowrap cursor-pointer select-none">
                        <input
                            name="scanline"
                            type="checkbox"
                            %SCANLINE%
                            class="w-5 h-5 shrink-0 accent-green-500 cursor-pointer">
                        <span>Varredura de radar</span>
                    </label>
                    <label class="flex flex-row items-center gap-2 whitespace-nowrap">
                        <span title="1.0 = normal, 2.0 = dobro, 0.5 = metade">Veloc. varredura:</span>
                        <input
                            id="scanSpeedInput"
                            name="scanspeed"
                            type="text"
                            inputmode="decimal"
                            lang="en"
                            pattern="[0-9]+([.][0-9]+)?"
                            placeholder="1.0"
                            autocomplete="off"
                            autocorrect="off"
                            spellcheck="false"
                            title="Use ponto como separador decimal, ex: 1.5 - 0.1 a 5.0"
                            value='%SCANSPEED%'
                            class="border border-green-500 bg-gray-900 w-20 px-2 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                        <span class="opacity-70 text-xs">x</span>
                    </label>
                    <label class="flex flex-row items-center gap-2 whitespace-nowrap cursor-pointer select-none">
                        <input
                            name="infotext"
                            type="checkbox"
                            %INFOTEXT%
                            class="w-5 h-5 shrink-0 accent-green-500 cursor-pointer">
                        <span>Aeronave Info</span>
                    </label>
                    <label class="flex flex-row items-center gap-2 whitespace-nowrap cursor-pointer select-none">
                        <input
                            name="triangle"
                            type="checkbox"
                            %TRIANGLE%
                            class="w-5 h-5 shrink-0 accent-green-500 cursor-pointer">
                        <span>Direcional Aeronave</span>
                    </label>
                </div>

                <div class="flex flex-col sm:flex-row gap-4 sm:gap-5">
                    <input
                        type="submit"
                        value="Salvar e reiniciar"
                        class="bg-green-500 text-black font-bold mt-2 px-6 py-3 text-lg sm:text-base rounded cursor-pointer hover:bg-green-400 active:bg-green-600 w-full sm:w-auto">

                        <div id="result" class="mt-4 px-1 sm:px-10"></div>
                </div>
            </form>
        </fieldset>

        <div class="w-full max-w-2xl mx-auto sm:m-10 mt-4 text-center flex flex-col sm:flex-row gap-3 justify-center">
            <a href="https://map.opensky-network.org/" target="_blank" rel="noopener"
                class="inline-block border border-green-500 px-6 py-3 text-lg sm:text-base rounded hover:bg-green-500 hover:text-black">Abrir mapa OpenSky em nova aba</a>
            <a href="https://adsb.lol/" target="_blank" rel="noopener"
                class="inline-block border border-green-500 px-6 py-3 text-lg sm:text-base rounded hover:bg-green-500 hover:text-black">Abrir adsb.lol em nova aba</a>
        </div>

        <script>
            (function() {
                // presets: mesma base do firmware (Airports.h). SBAN = default.
                const PRESETS = {
                    SBAN: { lat: '-16.2292', lon: '-48.9643' },
                    SBGR: { lat: '-23.4356', lon: '-46.4731' },
                    SBGO: { lat: '-16.6321', lon: '-49.2207' },
                    SBBR: { lat: '-15.8692', lon: '-47.9208' }
                };
                const sel = document.getElementById('airportPreset');
                const latEl = document.getElementById('latInput');
                const lonEl = document.getElementById('lonInput');
                function detect() {
                    if (!sel || !latEl || !lonEl) return;
                    const la = (latEl.value || '').replace(',', '.').trim();
                    const lo = (lonEl.value || '').replace(',', '.').trim();
                    let found = 'custom';
                    for (const k in PRESETS) {
                        if (Math.abs(parseFloat(la) - parseFloat(PRESETS[k].lat)) < 0.002 &&
                            Math.abs(parseFloat(lo) - parseFloat(PRESETS[k].lon)) < 0.002) { found = k; break; }
                    }
                    // vazio (primeiro boot antigo) = SBAN default
                    if ((la === '' && lo === '') || (la === '0' && lo === '0')) found = 'SBAN';
                    sel.value = found;
                }
                if (sel) sel.addEventListener('change', () => {
                    const p = PRESETS[sel.value];
                    if (p && latEl && lonEl) { latEl.value = p.lat; lonEl.value = p.lon; }
                });
                if (latEl) latEl.addEventListener('input', () => { if (sel) sel.value = 'custom'; });
                if (lonEl) lonEl.addEventListener('input', () => { if (sel) sel.value = 'custom'; });
                detect();
            })();
            (function() {
                const input = document.getElementById('radiusInput');
                const hint = document.getElementById('radiusHint');
                const form = document.getElementById('cfg');
                const MIN = 0.05, MAX = 2.5, FACTOR = 1.25;
                function km(r) { return r * 111.32; }
                // aceita "1,25" ou "1.25", mas sempre devolve numero com ponto
                function parseDot(s) {
                    if (typeof s !== 'string') s = String(s == null ? '' : s);
                    return parseFloat(s.replace(',', '.'));
                }
                function refresh() {
                    const r = parseDot(input.value);
                    if (isFinite(r)) {
                        const k = km(r);
                        hint.textContent = '~' + (k < 10 ? k.toFixed(1) : Math.round(k)) +
                            ' km de raio | use ponto (.) ex: 1.250 | toque + / - na tela para zoom ao vivo';
                    }
                }
                document.getElementById('zoomIn').onclick = () => {
                    let r = parseDot(input.value) || 1.0;
                    input.value = Math.max(MIN, Math.min(MAX, r / FACTOR)).toFixed(3);
                    refresh();
                };
                document.getElementById('zoomOut').onclick = () => {
                    let r = parseDot(input.value) || 1.0;
                    input.value = Math.max(MIN, Math.min(MAX, r * FACTOR)).toFixed(3);
                    refresh();
                };
                // se o usuario digitar virgula, converte na hora para ponto
                input.addEventListener('input', () => {
                    const pos = input.selectionStart;
                    if (input.value.indexOf(',') !== -1) {
                        input.value = input.value.replace(/,/g, '.');
                        try { input.setSelectionRange(pos, pos); } catch (e) {}
                    }
                    refresh();
                });
                // garante ponto tambem no envio (caso cole "1,5")
                form.addEventListener('submit', () => {
                    input.value = input.value.replace(/,/g, '.');
                    ['latitude', 'longitude', 'scanspeed'].forEach(n => {
                        const el = form.querySelector('[name="' + n + '"]');
                        if (el) el.value = el.value.replace(/,/g, '.');
                    });
                });
                const spd = document.getElementById('scanSpeedInput');
                if (spd) spd.addEventListener('input', () => {
                    if (spd.value.indexOf(',') !== -1) spd.value = spd.value.replace(/,/g, '.');
                });
                refresh();
            })();
            document.getElementById('cfg').addEventListener('submit', function(e) {
                e.preventDefault();
                fetch(this.action, { method: 'POST', body: new FormData(this) })
                    .then(r => r.text())
                    .then(html => document.getElementById('result').innerHTML = html);
            });
        </script>
    </body>
</html>
)HTML";

void ConfigurationWebServer::EnsureNamespaceExists() {
    // On a brand new device the "config" NVS namespace, and every key in it,
    // has never been written (nothing has ever been saved via /save). Calling
    // getString() against a namespace or key that doesn't exist yet is what
    // triggers the abort()/crash-loop on boot - first for the missing
    // namespace, then again for each individual missing key. Pre-populating
    // every key with its real default here (checked via isKey(), so existing
    // saved values are never overwritten) means later reads always hit a key
    // that actually exists.
    prefs.begin("config", false);

    auto ensureDefault = [&](const char* key, const char* defaultValue) {
        if (!prefs.isKey(key)) {
            prefs.putString(key, defaultValue);
        }
    };

    ensureDefault("latitude", "-16.2292");
    ensureDefault("longitude", "-48.9643");
    ensureDefault("airport", "SBAN");
    ensureDefault("radius", "1.0");
    ensureDefault("opensky-id", "");
    ensureDefault("opensky-secret", "");
    ensureDefault("scanline", "true");
    ensureDefault("scanspeed", "1.0");
    ensureDefault("infotext", "true");
    ensureDefault("triangle", "true");

    prefs.end();
}

void ConfigurationWebServer::Initialise() {
    EnsureNamespaceExists();

    // start mDNS and check result
    if (!MDNS.begin("vooradar")) {
        Serial.println("[WARN] Failed to start mDNS. Continuing without mDNS...");
    }

    // Handle visit to config web server
    server.on("/", HTTP_GET, [&](AsyncWebServerRequest* request) {
        Serial.println("[GET] Handling request to config web server...");

        // read all values up front so the processor lambda can capture by value
        prefs.begin("config", true);
        String latitude = prefs.getString("latitude", "");
        String longitude = prefs.getString("longitude", "");
        const String radius = prefs.getString("radius", "1.0");
        const String openskyClientId = prefs.getString("opensky-id", "");
        String openskySecret = prefs.getString("opensky-secret", "");
        const String scanlineEnabled = prefs.getString("scanline", "true");
        const String scanSpeed = prefs.getString("scanspeed", "1.0");
        const String infoTextEnabled = prefs.getString("infotext", "true");
        const String triangleEnabled = prefs.getString("triangle", "true");
        prefs.end();
        // aparelhos antigos com NVS vazia caem no default SBAN/Anapolis
        if (latitude.isEmpty() && longitude.isEmpty()) {
            latitude = "-16.2292";
            longitude = "-48.9643";
        }

        // mask secret before sending to client
        std::fill(openskySecret.begin(), openskySecret.end(), '*');

        // template processor called once per %PLACEHOLDER% token found in CONFIG_HTML.
        AsyncWebServerResponse* response = request->beginResponse(
            200, "text/html; charset=utf-8",
            (const uint8_t*)CONFIG_HTML, sizeof(CONFIG_HTML) - 1,
            [latitude, longitude, radius, openskyClientId, openskySecret, scanlineEnabled, scanSpeed, infoTextEnabled, triangleEnabled]
            (const String& var) -> String {
                if (var == "LATITUDE")       return latitude;
                if (var == "LONGITUDE")      return longitude;
                if (var == "RADIUS")         return radius;
                if (var == "OPENSKY_ID")     return openskyClientId;
                if (var == "OPENSKY_SECRET") return openskySecret;
                if (var == "SCANLINE")       return scanlineEnabled == "true" ? "checked" : "";
                if (var == "SCANSPEED")      return scanSpeed;
                if (var == "INFOTEXT")       return infoTextEnabled == "true" ? "checked" : "";
                if (var == "TRIANGLE")       return triangleEnabled == "true" ? "checked" : "";
                return "";
            }
        );
        request->send(response);
        }
    );

    // Handle save submission to web server
    server.on("/save", HTTP_POST, [&](AsyncWebServerRequest* request) {
        Serial.println("[POST] Handling form submission to config web server...");

        // safe parameter retrieval helper lambda
        auto TrySaveParam = [request, this](const char* paramName) {
            const auto* param = request->getParam(paramName, true);
            if (param == nullptr)
                return false;

            prefs.putString(paramName, param->value());
            return true;
            };

        // numeros decimais: o firmware (atof/toDouble) so entende ponto.
        // Converte "1,25" -> "1.25" antes de salvar para nao truncar em "1".
        auto TrySaveDecimalParam = [request, this](const char* paramName) {
            const auto* param = request->getParam(paramName, true);
            if (param == nullptr)
                return false;

            String v = param->value();
            v.replace(",", ".");
            v.trim();
            prefs.putString(paramName, v);
            return true;
            };

        prefs.begin("config", false);

        TrySaveDecimalParam("latitude");
        TrySaveDecimalParam("longitude");
        TrySaveDecimalParam("radius");
        TrySaveDecimalParam("scanspeed");
        TrySaveParam("opensky-id");
        TrySaveParam("airport");

        const auto* param = request->getParam("opensky-secret", true);
        if (param != nullptr) {
            const String& secret = param->value();
            if (secret.indexOf('*') == -1) { // Special handling for secret: don't overwrite with masked value
                prefs.putString("opensky-secret", secret);
            }
        }

        prefs.putString("scanline", request->hasParam("scanline", true) ? "true" : "false");
        prefs.putString("triangle", request->hasParam("triangle", true) ? "true" : "false");
        prefs.putString("infotext", request->hasParam("infotext", true) ? "true" : "false");
        prefs.end();

        request->send(200, "text/html; charset=utf-8", "Salvo - reiniciando dispositivo...");
        ESP.restart();
        }
    );

    server.begin();
}

const String ConfigurationWebServer::GetStoredString(const char* key)
{
    prefs.begin("config", true);
    const String value = prefs.getString(key, "");
    prefs.end();
    return value;
}