#pragma once

// Principais aeroportos do Brasil (ICAO + coordenadas).
// Lista embarcada: mostra os que cairem na area visivel do radar.
// Coordenadas em graus decimais (aprox. da cabeceira principal).
struct Airport {
    const char* icao;
    float lat;
    float lon;
};

static constexpr Airport AIRPORTS[] = {
    {"SBAN", -16.2292f, -48.9643f}, // Anapolis (Base Aerea)
    {"SBGR", -23.4356f, -46.4731f}, // Guarulhos
    {"SBSP", -23.6267f, -46.6564f}, // Congonhas
    {"SBKP", -23.0074f, -47.1345f}, // Viracopos
    {"SBRJ", -22.9104f, -43.1631f}, // Santos Dumont
    {"SBGL", -22.8099f, -43.2505f}, // Galeao
    {"SBBR", -15.8692f, -47.9208f}, // Brasilia
    {"SBCF", -19.6244f, -43.9719f}, // Confins
    {"SBBH", -19.8512f, -43.9506f}, // Pampulha
    {"SBCT", -25.5305f, -49.1758f}, // Curitiba
    {"SBPA", -29.9944f, -51.1714f}, // Porto Alegre
    {"SBSV", -12.9081f, -38.3303f}, // Salvador
    {"SBRF", -8.1264f,  -34.9228f}, // Recife
    {"SBGO", -16.6321f, -49.2207f}, // Goiania
    {"SBEG", -3.0386f,  -60.0497f}, // Manaus
    {"SBBE", -1.3792f,  -48.4762f}, // Belem
    {"SBFL", -27.6706f, -48.5477f}, // Florianopolis
    {"SBFZ", -3.7763f,  -38.5326f}, // Fortaleza
    {"SBNT", -5.9114f,  -35.2476f}, // Natal
    {"SBJP", -7.1480f,  -34.8636f}, // Joao Pessoa
    {"SBMO", -9.5109f,  -35.7916f}, // Maceio
    {"SBAR", -10.9840f, -37.0714f}, // Aracaju
    {"SBVT", -20.2581f, -40.2894f}, // Vitoria
    {"SBCG", -20.4694f, -54.6725f}, // Campo Grande
    {"SBCY", -15.6524f, -56.0982f}, // Cuiaba
    {"SBSL", -2.5894f,  -44.2359f}, // Sao Luis
    {"SBFN", -3.8549f,  -32.4233f}, // Fernando de Noronha
    {"SBTE", -5.0599f,  -42.8225f}, // Teresina
    {"SBPL", -9.3624f,  -40.5692f}, // Petrolina
    {"SBPV", -8.7093f,  -63.9023f}, // Porto Velho
    {"SBRB", -9.8691f,  -67.8939f}, // Rio Branco
    {"SBBO", -2.8459f,  -60.6908f}, // Boa Vista
    {"SBFI", -25.5968f, -54.4872f}, // Foz do Iguacu
    {"SBCH", -27.1344f, -52.6568f}, // Chapeco
    {"SBNF", -26.8797f, -48.6508f}, // Navegantes
    {"SBJV", -26.2248f, -48.8004f}, // Joinville
    {"SBUR", -18.8827f, -48.2256f}, // Uberlandia
    {"SBRP", -21.1363f, -47.7768f}, // Ribeirao Preto
};

static constexpr int NUM_AIRPORTS = sizeof(AIRPORTS) / sizeof(AIRPORTS[0]);

// Presets da tela de aeroportos / painel web. Indice 0 = default (Anapolis).
// Nomes sem acento (fonte do TFT nao tem glifos).
struct PresetAirport {
    const char* icao;
    const char* city;
    float lat;
    float lon;
};

static constexpr PresetAirport PRESET_AIRPORTS[] = {
    {"SBAN", "Anapolis",  -16.2292f, -48.9643f},
    {"SBGR", "Guarulhos", -23.4356f, -46.4731f},
    {"SBGO", "Goiania",   -16.6321f, -49.2207f},
    {"SBBR", "Brasilia",  -15.8692f, -47.9208f},
};

static constexpr int NUM_PRESETS = sizeof(PRESET_AIRPORTS) / sizeof(PRESET_AIRPORTS[0]);
