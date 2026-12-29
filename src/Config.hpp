#pragma once
#include <Geode/Geode.hpp>
#include <string>

static const char* MODES[] = {"Deco nivel", "BG deco", "G deco", "Dibujo"};
static const char* DECOS[] = {"Brillo", "Pulso", "Varillas", "Nubes"};
static const int IDS[] = {503, 50, 15, 48};
static const char* COLORS[] = {"Neon", "Fuego", "Hielo"};
static const cocos2d::ccColor3B PAL[3][3] = {
    {{0,140,255}, {150,50,255}, {255,70,190}},
    {{255,40,0}, {255,130,0}, {255,220,0}},
    {{255,255,255}, {120,220,255}, {40,100,255}}
};

static int g_mode = 0, g_deco = 0, g_color = 0;
static std::string g_image, g_type;
