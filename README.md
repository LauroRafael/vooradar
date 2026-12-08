<div align="center">

# 🛩️ Voo Radar

### Radar de aeronaves ADS-B com ESP32 + display CYD, usando dados da OpenSky Network

[![ESP32](https://img.shields.io/badge/ESP32-ESP32Dev-000000?logo=espressif&logoColor=white)](https://www.espressif.com/)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Build-FF7F00?logo=platformio&logoColor=white)](https://platformio.org/)
[![Arduino](https://img.shields.io/badge/Arduino-Framework-00979D?logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![LovyanGFX](https://img.shields.io/badge/LovyanGFX-1.3.1-00C853?logoColor=white)](https://github.com/lovyan03/LovyanGFX)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

<br />

**[🐛 Report Bug](../../issues)** · **[💡 Request Feature](../../issues)**

</div>

---

## ✨ Features

| Feature | Description |
|---------|-------------|
| 📡 **Radar 240×240** | Sprite dedicado com anéis de alcance e varredura animada |
| 🌀 **Varredura animada** | Sweep com rastro e velocidade configurável (`scanspeed` 0.1–5.0x) |
| ✈️ **Aeronaves ao vivo** | Dados da OpenSky Network com predição de posição + blend suave |
| 🧭 **Ícones direcionais** | Bitmap do avião rotacionado pelo `trueTrack` real |
| 🏷️ **Info de voo** | Callsign, velocidade (kt) e altitude (ft) ao lado do alvo |
| 🛬 **Aeroportos** | Pins amarelos com ICAO, só os que estão na vista atual |
| 🏠 **HOME / CASA** | Mira branca no ponto de origem + seta de borda quando fora da vista |
| 🔍 **Zoom touch** | Botões `-` / `+` com auto-repeat e zoom suave animado (0.05°–2.5°) |
| 🖐️ **Pan por arrasto** | Arraste o radar para explorar, botão `H` volta pra casa |
| 🧭 **Norte pra cima** | Rosa com N/S/L/O + etiquetas de alcance em km nos anéis |
| 👆 **Touch calibrável** | Calibração interativa (4 setas), BOOT segurado força recalibrar |
| 📶 **WiFiManager** | Portal `VooRadar-Setup` para configurar o WiFi sem recompilar |
| 🌐 **Painel web** | Ajuste lat/lon, raio, OpenSky ID/Secret, varredura e textos via browser |
| 🗺️ **Mapa OpenSky** | Botão na interface web que abre o mapa oficial em nova aba |

---

## 🚀 Getting Started

### Prerequisites

- **VS Code** + extensão **PlatformIO IDE**
- **ESP32-2432S028R (CYD)** — Cheap Yellow Display (ILI9341 320×240 + XPT2046)
- Cabo USB de dados
- Conta na [OpenSky Network](https://opensky-network.org/) (opcional, mas aumenta a cota de 400 para 4000 req/dia)

### Installation

```bash
# Clone o repositório
git clone https://github.com/LauroRafael/vooradar.git
cd voo-radar-CYD

# Build
pio run

# Flash (CYD conectado via USB)
pio run -t upload

# Monitor serial (115200)
pio device monitor
```

> Se o upload der timeout, segure **BOOT**, clique em **RESET**, solte o BOOT quando o upload começar.

### Touch: primeira calibração

1. Segure o botão **BOOT** (atrás/ao lado do USB) e ligue o CYD
2. Toque na ponta das **4 setas** dos cantos
3. A calibração é salva na NVS — nas próximas vezes liga direto

Sem toque em 8s o boot pula a calibração e abre o WiFi/web normalmente.

---

## ⚙️ Configuração

### 1. WiFi

Na primeira inicialização o display mostra **"Connecting to WiFi..."**. Conecte-se no hotspot **`VooRadar-Setup`** pelo celular/PC e informe sua rede.

### 2. Painel web

Após conectar no WiFi, acesse **`http://vooradar.local`** (ou o IP mostrado no Serial Monitor):

| Campo | Descrição |
|-------|-----------|
| Latitude / Longitude | Centro do radar (sua antena) |
| Raio (Zoom) | Alcance em graus decimais (0.05–2.5), use ponto: `1.250` |
| OpenSky Client ID / Secret | Credenciais da API (deixe vazio para modo anônimo) |
| Varredura de radar | Liga/desliga o sweep animado |
| Veloc. varredura | `1.0` = normal (~19s/volta), até `5.0` |
| Aeronave Info | Mostra callsign/velocidade/altitude |
| Direcional Aeronave | Ícone rotacionado (desligado = ponto verde) |

Clique em **Salvar e reiniciar**. O botão **Abrir mapa OpenSky em nova aba** abre o [mapa oficial](https://map.opensky-network.org/) para comparar com o radar local.

> `credentials.json` (se existir localmente) é **ignorado pelo git** — as credenciais valem as salvas via painel web (NVS).

---

## 🛠️ Tech Stack

- **Board:** ESP32 Dev + display CYD ESP32-2432S028R (ILI9341 + XPT2046 via software SPI)
- **Framework:** Arduino + PlatformIO
- **Gráficos:** LovyanGFX 1.3.1 (sprite 240×240 8bpp + `pushRotateZoom` pros ícones)
- **WiFi:** WiFiManager 2.0.17
- **Web:** ESP Async WebServer 3.0.6 + AsyncTCP 3.3.2
- **JSON:** ArduinoJson 7.4.3 (com filtro de campos pra economizar RAM)
- **Dados:** adsb.fi `v3 lat/lon/dist` (principal, polling ~15s, ft/kt nativos) + fallback OpenSky `states/all` (bbox segue o pan, respeita cota 400/4000 por dia)

---

## 📁 Project Structure

```
.
├── include/
│   ├── LGFX.h               # Config do CYD: ILI9341 + XPT2046 + backlight
│   ├── Airports.h           # Base de aeroportos (ICAO + lat/lon)
│   ├── DrawHelpers.h        # Varredura do radar (scanlines)
│   ├── JsonParser.h         # Parse genérico via ArduinoJson
│   ├── PlaneIcons.h         # Bitmap do avião (nariz pra cima)
│   └── WiFiManagerHelpers.h # Portal WiFi VooRadar-Setup
├── src/
│   ├── main.cpp                     # Setup/loop, touch, zoom bar, radar sprite
│   ├── AircraftManager.cpp/.h      # Fetch, tracking, pan/zoom, desenho
│   ├── ConfigurationWebServer.cpp/.h # Painel web + NVS
│   ├── HttpRequestManager.cpp/.h   # Cliente HTTP
│   ├── OpenSkyAuthTokenHandler.cpp/.h # OAuth OpenSky
│   └── models/
│       ├── Aircraft.cpp/.h        # Modelo da aeronave
│       └── TrackedAircraft.h      # Predição + blend entre updates
├── platformio.ini           # Env esp32dev, partição huge_app
└── LICENSE                  # MIT
```

---

## 🏗️ Build

```bash
# Build
pio run

# Flash
pio run -t upload

# Monitor
pio device monitor -b 115200
```

Partição usada: `huge_app.csv` (firmware ~1.3 MB).

---

## 🤝 Contributing

Contribuições são bem-vindas! Sinta-se à vontade para abrir uma issue ou enviar um pull request.

1. Fork o projeto
2. Crie sua feature branch (`git checkout -b feature/minha-feature`)
3. Commit suas mudanças (`git commit -m 'Add minha feature'`)
4. Push para a branch (`git push origin feature/minha-feature`)
5. Abra um Pull Request

---

## 💖 Support the Project

If you enjoy this project and want to support its development, consider buying me a coffee!

<div align="center">

[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support%20Me-FF5E5B?logo=ko-fi&logoColor=white&style=for-the-badge)](https://ko-fi.com/laurorafael)

<a href="https://ko-fi.com/laurorafael">
  <img src="https://storage.ko-fi.com/cdn/kofi2.png?v=3" alt="Buy Me a Coffee at ko-fi.com" height="50" />
</a>

</div>

---

## 📄 License

This project is open source and available under the [MIT License](LICENSE).

---

<div align="center">

Made with ❤️ by [Lauro Rafael](https://lartecnologia.com.br) — **LAR Tecnologia**

[![GitHub](https://img.shields.io/badge/GitHub-LauroRafael-181717?logo=github&logoColor=white)](https://github.com/LauroRafael)

</div>
