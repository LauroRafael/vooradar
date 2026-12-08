#pragma once

#include <map>
#include <vector>
#include <Preferences.h>

#include "models/TrackedAircraft.h"
#include "ConfigurationWebServer.h"
#include "OpenSkyAuthTokenHandler.h"
#include "LGFX.h"
#include "PlaneIcons.h"

class AircraftManager
{
private:
    double lat = 0.0;
    double lon = 0.0;
    double rad = 0.2;
    // smoothed copy used for rendering so pinch/tap zooms animate
    // instead of jumping. `rad` is the target, displayRad eases toward it.
    double displayRad = 0.2;
    // pan: view centre. Starts at home (config lat/lon); dragging moves it.
    // Fetch bounding box follows the view so exploring loads new targets.
    double viewLat = 0.0;
    double viewLon = 0.0;
    unsigned long lastZoomChange = 0;
    bool radiusDirty = false;

    static constexpr double RADIUS_MIN = 0.05;  // ~5.5 km, street level
    static constexpr double RADIUS_MAX = 2.5;   // ~277 km, matches /save limit
    static constexpr double ZOOM_FACTOR = 1.25; // per tap: 25% in/out
    static constexpr unsigned long RADIUS_SAVE_DELAY_MS = 2000; // NVS wear guard
    std::map<String, TrackedAircraft> trackedAircraft;

    bool displayInfoText = true;
    bool displayTriangles = true;

    unsigned long fetchInterval = 0; // OpenSky (fallback): 400/dia anonimo, 4000/dia autenticado
    unsigned long lastOpenSkyFetch = 999999;
    // adsb.fi (fonte principal): limite de 1 req/s -> polling de 15s tem folga enorme
    static constexpr unsigned long ADSBFI_INTERVAL_MS = 15000;
    static constexpr unsigned long ADSBFI_REFETCH_THROTTLE_MS = 10000;
    // inicial forca o primeiro fetch imediato no boot (wrap-around proposital de unsigned)
    unsigned long lastAdsbfiFetch = 0UL - ADSBFI_INTERVAL_MS;

    ConfigurationWebServer& configServer;
    OpenSkyAuthTokenHandler& authHandler;
    HttpRequestManager& http;
    LGFX& tft;
    Preferences prefs;

    // holds the single "nose up" plane bitmap; rotated per-aircraft in DrawAircraftIcon
    // via pushRotateZoom instead of keeping separate bitmaps for each direction.
    mutable LGFX_Sprite planeIconSprite;

    void DrawRadarCircles(LGFX_Sprite& backbuffer) const;
    void DrawCardinalPoints(LGFX_Sprite& backbuffer) const;
    void DrawRangeLabels(LGFX_Sprite& backbuffer) const;
    void DrawAirports(LGFX_Sprite& backbuffer) const;
    void DrawHome(LGFX_Sprite& backbuffer) const;
    // fontes de dados: adsb.fi (principal, ~15s) + OpenSky (fallback, respeita cota)
    bool FetchAdsbfi();
    bool FetchOpenSky();
    void MergeAircraft(std::vector<Aircraft>& aircraft, unsigned long now);
    void ClampAndApplyRadius(double value);
    std::pair<int, int> ProjectCoordinateToScreen(float predLat, float predLon) const;
    void DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    void DrawAircraftIcon(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;

public:
    AircraftManager(ConfigurationWebServer& config, OpenSkyAuthTokenHandler& auth, HttpRequestManager& httpManager, LGFX& tftGfx)
        : configServer(config), authHandler(auth), http(httpManager), tft(tftGfx), planeIconSprite(&tftGfx)
    {
    }
    ~AircraftManager() = default;

    void Initialise();
    void Update();
    void Draw(LGFX_Sprite& backbuffer);

    // live zoom: no restart needed, persists to NVS (debounced)
    void ZoomIn();   // "+" = see less area (smaller radius)
    void ZoomOut();  // "-" = see more area (larger radius)
    void SetRadius(double value);
    double GetRadius() const { return rad; }
    double GetDisplayRadius() const { return displayRad; }

    // livre pan: arrastar move o centro da vista; casa volta pra config
    void PanByPixels(int dxPixels, int dyPixels, int screenSize);
    void PanEnded();
    void Recenter();
    void RequestRefetch();
    bool IsPanned() const;
    double GetViewLat() const { return viewLat; }
    double GetViewLon() const { return viewLon; }
    // troca a base (preset de aeroporto): atualiza casa + vista e persiste na NVS
    void SetHome(double newLat, double newLon);
    double GetHomeLat() const { return lat; }
    double GetHomeLon() const { return lon; }
};