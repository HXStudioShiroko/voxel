#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <d2d1.h>
#include <dwrite.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <wincodec.h>

#include <vector>
#include <array>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
#include <chrono>
#include <thread>
#include <atomic>
#include <mutex>
#include <random>
#include <memory>
#include <fstream> // 如果没有的话加上
#include "json.hpp" // 引入 JSON 解析
#include <queue>   // ★ 加上这个，解决 C2039: "queue": 不是 "std" 的成员
#include <array>   // ★ 加上这个，解决 std::array 的类型错误

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

using namespace DirectX;
using namespace std;
using Microsoft::WRL::ComPtr;
using json = nlohmann::json;

// ============================================================
// Section 1. 全局常量
// ============================================================
struct ModSettings {
    bool  loaded = false;
    float skyColor[3] = {0.55f, 0.65f, 0.80f};
    bool  fogEnable = true;
    float fogDensity = 0.01f;
    float fogColor[3] = {0.55f, 0.65f, 0.80f};
    float noiseAmplitude = 1.0f;
    bool  flatMode = false;
    // ★ 新增属性
    bool  noHeightLimit = false;
    bool  gridMode = false;
    bool  cyberRuinMode = false;   // ★ 赛博废墟巨构
} g_modSettings; // <--- 千万别漏了这里的 ; 分号
static const int CHUNK_SIZE = 16;
static const int CHUNK_AREA = CHUNK_SIZE * CHUNK_SIZE;
static const int RH = 1024;
static const int RY0 = -60;
static const int RY1 = RY0 + RH;
static const int SEA_LEVEL = 63;

static const size_t CHUNK_BLOCK_COUNT = (size_t)CHUNK_AREA * RH;
static const size_t CHUNK_BIOME_COUNT = (size_t)CHUNK_AREA;

static const int LOAD_RADIUS   = 10;
static const int UNLOAD_RADIUS = 14;
static const int LOAD_BUDGET_PER_FRAME = 2;
static const int STARTUP_FAST_LOAD_UNTIL = 100;
static const int LOAD_BUDGET_FAST = 4;

static const int MAX_MESH_REBUILD_PER_FRAME = 8;

static const float RENDER_DISTANCE = 320.0f;

// ★ 运行时可视距离（赛博废墟巨构需要更大的视野，否则完全看不出巨构体量）
static int   g_loadRadius     = LOAD_RADIUS;
static int   g_unloadRadius   = UNLOAD_RADIUS;
static float g_renderDistance = RENDER_DISTANCE;

// ★ 粒子系统
static const int   MAX_PARTICLES       = 4096;
static const float PARTICLE_GRAVITY    = 18.0f;
static const int   PARTICLES_PER_BREAK = 24;

static const float PLAYER_WIDTH      = 0.6f;
static const float PLAYER_HEIGHT     = 1.8f;
static const float PLAYER_HALF_W     = PLAYER_WIDTH * 0.5f;
static const float PLAYER_EYE_HEIGHT = 1.62f;
static const float GRAVITY           = 10.0f;

static const float WALK_SPEED_NORMAL = 4.0f;
static const float WALK_SPEED_SPRINT = 7.0f;

static const float JUMP_VELOCITY     = 5.477f;
static const float SWIM_UP_SPEED     = 3.0f;
static const float SWIM_DOWN_SPEED   = -2.0f;
static const float FLY_SPEED         = 60.0f;
static const float TERMINAL_VELOCITY = -80.0f;

static int  g_width  = 1280;
static int  g_height = 720;

// ★ 嵌入资源 ID
#define IDR_STONE         101
#define IDR_DEEPSLATE     102
#define IDR_DIRT          103
#define IDR_SAND          104
#define IDR_GRASS_TOP     105
#define IDR_LOG_TOP       106
#define IDR_LOG_SIDE      107
#define IDR_TUFF          108
#define IDR_CALCITE       109
#define IDR_ANDESITE      110
#define IDR_DIORITE       111
#define IDR_GRANITE       112
#define IDR_PODZOL_TOP    113
#define IDR_PODZOL_SIDE   114
#define IDR_MYCELIUM      115
#define IDR_MUD           116
#define IDR_RED_SAND      117
#define IDR_GRAVEL        118
#define IDR_CLAY          119
#define IDR_SANDSTONE     120
#define IDR_RED_SANDSTONE 121
#define IDR_TERRACOTTA    122
#define IDR_PLANKS        123
#define IDR_COAL_ORE      124
#define IDR_IRON_ORE      125
#define IDR_COPPER_ORE    126
#define IDR_GOLD_ORE      127
#define IDR_REDSTONE_ORE  128
#define IDR_LAPIS_ORE     129
#define IDR_DIAMOND_ORE   130
#define IDR_EMERALD_ORE   131

enum TexLayer : uint8_t {
    TEX_STONE         = 0,
    TEX_DEEPSLATE     = 1,
    TEX_DIRT          = 2,
    TEX_SAND          = 3,
    TEX_GRASS_TOP     = 4,
    TEX_LOG_TOP       = 5,
    TEX_LOG_SIDE      = 6,
    TEX_TUFF          = 7,
    TEX_CALCITE       = 8,
    TEX_ANDESITE      = 9,
    TEX_DIORITE       = 10,
    TEX_GRANITE       = 11,
    TEX_PODZOL_TOP    = 12,
    TEX_PODZOL_SIDE   = 13,
    TEX_MYCELIUM      = 14,
    TEX_MUD           = 15,
    TEX_RED_SAND      = 16,
    TEX_GRAVEL        = 17,
    TEX_CLAY          = 18,
    TEX_SANDSTONE     = 19,
    TEX_RED_SANDSTONE = 20,
    TEX_TERRACOTTA    = 21,
    TEX_PLANKS        = 22,
    TEX_COAL_ORE      = 23,
    TEX_IRON_ORE      = 24,
    TEX_COPPER_ORE    = 25,
    TEX_GOLD_ORE      = 26,
    TEX_REDSTONE_ORE  = 27,
    TEX_LAPIS_ORE     = 28,
    TEX_DIAMOND_ORE   = 29,
    TEX_EMERALD_ORE   = 30,
    TEX_COUNT         = 31,
    TEX_NONE          = 255
};

// ============================================================
// Section 2. 方块
// ============================================================
enum class Block : uint8_t {
    AIR = 0,
    STONE, DEEPSLATE, TUFF, CALCITE,
    ANDESITE, DIORITE, GRANITE,
    DIRT, GRASS, PODZOL, MYCELIUM, MUD,
    SAND, RED_SAND, GRAVEL, CLAY,
    SANDSTONE, RED_SANDSTONE, TERRACOTTA,
    SNOW_BLOCK, ICE, PACKED_ICE, BLUE_ICE,
    WATER, LAVA,
    COAL_ORE, IRON_ORE, COPPER_ORE, GOLD_ORE,
    REDSTONE_ORE, LAPIS_ORE, DIAMOND_ORE, EMERALD_ORE,
    OAK_LOG, OAK_LEAVES, SPRUCE_LOG, SPRUCE_LEAVES,
    BIRCH_LOG, BIRCH_LEAVES, JUNGLE_LOG, JUNGLE_LEAVES,
    ACACIA_LOG, ACACIA_LEAVES, DARK_OAK_LOG, DARK_OAK_LEAVES,
    CACTUS, DEAD_BUSH, SHORT_GRASS, TALL_GRASS, FERN,
    MOSS_CARPET, MUSHROOM_RED, MUSHROOM_BROWN,
    SUGAR_CANE, BAMBOO, VINE,
    GLASS, BRICK, PLANKS,
    COUNT
};
static const int BLOCK_COUNT = (int)Block::COUNT;

struct BlockInfo {
    uint8_t r, g, b;
    bool  transparent;
    bool  liquid;
    bool  solid;
    uint8_t tex[6];
};
static BlockInfo g_blockInfo[BLOCK_COUNT];

static void initBlockInfo() {
    for (int i = 0; i < BLOCK_COUNT; i++)
        g_blockInfo[i] = { 128, 128, 128, false, false, true,
                           {TEX_NONE, TEX_NONE, TEX_NONE, TEX_NONE, TEX_NONE, TEX_NONE} };

    auto set = [](Block b, uint8_t r, uint8_t g, uint8_t bl,
                  bool trans = false, bool liq = false, bool sol = true) {
        g_blockInfo[(int)b] = { r, g, bl, trans, liq, sol,
                                {TEX_NONE, TEX_NONE, TEX_NONE, TEX_NONE, TEX_NONE, TEX_NONE} };
    };
    auto setTexAll = [](Block b, uint8_t layer) {
        for (int i = 0; i < 6; i++) g_blockInfo[(int)b].tex[i] = layer;
    };
    auto setTexFaces = [](Block b, uint8_t top, uint8_t bottom, uint8_t side) {
        g_blockInfo[(int)b].tex[0] = side;
        g_blockInfo[(int)b].tex[1] = side;
        g_blockInfo[(int)b].tex[2] = top;
        g_blockInfo[(int)b].tex[3] = bottom;
        g_blockInfo[(int)b].tex[4] = side;
        g_blockInfo[(int)b].tex[5] = side;
    };

    set(Block::AIR, 0,0,0, true, false, false);
    set(Block::STONE,         130,134,128);
    set(Block::DEEPSLATE,      64, 64, 68);
    set(Block::TUFF,           90, 88, 84);
    set(Block::CALCITE,       200,198,192);
    set(Block::ANDESITE,      120,120,122);
    set(Block::DIORITE,       190,190,188);
    set(Block::GRANITE,       160,130,120);
    set(Block::DIRT,           95, 70, 50);
    set(Block::GRASS,         114,173, 78);
    set(Block::PODZOL,         75, 60, 40);
    set(Block::MYCELIUM,      140,120,130);
    set(Block::MUD,            60, 50, 40);
    set(Block::SAND,          218,210,170);
    set(Block::RED_SAND,      190,110, 60);
    set(Block::GRAVEL,        130,128,126);
    set(Block::CLAY,          160,160,175);
    set(Block::SANDSTONE,     220,210,170);
    set(Block::RED_SANDSTONE, 200,120, 70);
    set(Block::TERRACOTTA,    180,100, 80);
    set(Block::SNOW_BLOCK,    240,245,250);
    set(Block::ICE,           170,200,230, true);
    set(Block::PACKED_ICE,    140,180,220);
    set(Block::BLUE_ICE,      120,160,220, true);
    set(Block::WATER,          59,124,191, true, true, false);
    set(Block::LAVA,          230,120, 30, false, true, false);
    set(Block::COAL_ORE,       40, 40, 40);
    set(Block::IRON_ORE,      200,160,120);
    set(Block::COPPER_ORE,    200,130, 80);
    set(Block::GOLD_ORE,      240,210, 70);
    set(Block::REDSTONE_ORE,  200, 40, 40);
    set(Block::LAPIS_ORE,      40, 70,180);
    set(Block::DIAMOND_ORE,    90,220,220);
    set(Block::EMERALD_ORE,    60,200,110);
    set(Block::OAK_LOG,       107, 79, 58);
    set(Block::OAK_LEAVES,     57,112, 44, true);
    set(Block::SPRUCE_LOG,     90, 70, 50);
    set(Block::SPRUCE_LEAVES,  45, 90, 45, true);
    set(Block::BIRCH_LOG,     200,190,170);
    set(Block::BIRCH_LEAVES,   90,150, 70, true);
    set(Block::JUNGLE_LOG,     90, 65, 45);
    set(Block::JUNGLE_LEAVES,  60,130, 50, true);
    set(Block::ACACIA_LOG,    120, 90, 60);
    set(Block::ACACIA_LEAVES,  90,130, 60, true);
    set(Block::DARK_OAK_LOG,   80, 60, 45);
    set(Block::DARK_OAK_LEAVES,50,100, 50, true);
    set(Block::CACTUS,         70,130, 70, true);
    set(Block::DEAD_BUSH,     120, 90, 60, true);
    set(Block::SHORT_GRASS,    80,160, 60, true);
    set(Block::TALL_GRASS,     90,170, 70, true);
    set(Block::FERN,           60,130, 70, true);
    set(Block::MOSS_CARPET,    70,110, 60, true);
    set(Block::MUSHROOM_RED,  200, 60, 60, true);
    set(Block::MUSHROOM_BROWN,160,120, 80, true);
    set(Block::SUGAR_CANE,    150,190,100, true);
    set(Block::BAMBOO,         90,170, 80, true);
    set(Block::VINE,           60,110, 60, true);
    set(Block::GLASS,         180,200,220, true);
    set(Block::BRICK,         150, 80, 60);
    set(Block::PLANKS,        160,120, 80);

    setTexAll(Block::STONE,     TEX_STONE);
    setTexAll(Block::DEEPSLATE, TEX_DEEPSLATE);
    setTexAll(Block::TUFF,      TEX_TUFF);
    setTexAll(Block::CALCITE,   TEX_CALCITE);
    setTexAll(Block::ANDESITE,  TEX_ANDESITE);
    setTexAll(Block::DIORITE,   TEX_DIORITE);
    setTexAll(Block::GRANITE,   TEX_GRANITE);

    setTexAll(Block::DIRT,      TEX_DIRT);
    setTexFaces(Block::GRASS,     TEX_GRASS_TOP, TEX_DIRT, TEX_DIRT);
    setTexFaces(Block::PODZOL,    TEX_PODZOL_TOP, TEX_DIRT, TEX_PODZOL_SIDE);
    setTexAll(Block::MYCELIUM,  TEX_MYCELIUM);
    setTexAll(Block::MUD,       TEX_MUD);

    setTexAll(Block::SAND,           TEX_SAND);
    setTexAll(Block::RED_SAND,       TEX_RED_SAND);
    setTexAll(Block::GRAVEL,         TEX_GRAVEL);
    setTexAll(Block::CLAY,           TEX_CLAY);
    setTexAll(Block::SANDSTONE,      TEX_SANDSTONE);
    setTexAll(Block::RED_SANDSTONE,  TEX_RED_SANDSTONE);
    setTexAll(Block::TERRACOTTA,     TEX_TERRACOTTA);

    setTexFaces(Block::OAK_LOG,      TEX_LOG_TOP, TEX_LOG_TOP, TEX_LOG_SIDE);
    setTexFaces(Block::SPRUCE_LOG,   TEX_LOG_TOP, TEX_LOG_TOP, TEX_LOG_SIDE);
    setTexFaces(Block::BIRCH_LOG,    TEX_LOG_TOP, TEX_LOG_TOP, TEX_LOG_SIDE);
    setTexFaces(Block::JUNGLE_LOG,   TEX_LOG_TOP, TEX_LOG_TOP, TEX_LOG_SIDE);
    setTexFaces(Block::ACACIA_LOG,   TEX_LOG_TOP, TEX_LOG_TOP, TEX_LOG_SIDE);
    setTexFaces(Block::DARK_OAK_LOG, TEX_LOG_TOP, TEX_LOG_TOP, TEX_LOG_SIDE);
    setTexAll(Block::PLANKS,         TEX_PLANKS);

    setTexAll(Block::COAL_ORE,     TEX_COAL_ORE);
    setTexAll(Block::IRON_ORE,     TEX_IRON_ORE);
    setTexAll(Block::COPPER_ORE,   TEX_COPPER_ORE);
    setTexAll(Block::GOLD_ORE,     TEX_GOLD_ORE);
    setTexAll(Block::REDSTONE_ORE, TEX_REDSTONE_ORE);
    setTexAll(Block::LAPIS_ORE,    TEX_LAPIS_ORE);
    setTexAll(Block::DIAMOND_ORE,  TEX_DIAMOND_ORE);
    setTexAll(Block::EMERALD_ORE,  TEX_EMERALD_ORE);
}

inline bool isTransparent(Block b) { return g_blockInfo[(int)b].transparent; }
inline bool isOpaqueBlock(Block b) { return b != Block::AIR && !isTransparent(b); }
inline bool isSolidBlock(Block b) {
    return b != Block::AIR && b != Block::WATER && b != Block::LAVA && !isTransparent(b);
}

static const Block g_selectableBlocks[] = {
    Block::STONE, Block::DEEPSLATE, Block::TUFF, Block::CALCITE,
    Block::ANDESITE, Block::DIORITE, Block::GRANITE,
    Block::DIRT, Block::GRASS, Block::PODZOL, Block::MYCELIUM, Block::MUD,
    Block::SAND, Block::RED_SAND, Block::GRAVEL, Block::CLAY,
    Block::SANDSTONE, Block::RED_SANDSTONE, Block::TERRACOTTA,
    Block::SNOW_BLOCK, Block::ICE, Block::PACKED_ICE, Block::BLUE_ICE,
    Block::WATER, Block::LAVA,
    Block::COAL_ORE, Block::IRON_ORE, Block::COPPER_ORE, Block::GOLD_ORE,
    Block::REDSTONE_ORE, Block::LAPIS_ORE, Block::DIAMOND_ORE, Block::EMERALD_ORE,
    Block::OAK_LOG, Block::OAK_LEAVES, Block::SPRUCE_LOG, Block::SPRUCE_LEAVES,
    Block::BIRCH_LOG, Block::BIRCH_LEAVES, Block::JUNGLE_LOG, Block::JUNGLE_LEAVES,
    Block::ACACIA_LOG, Block::ACACIA_LEAVES, Block::DARK_OAK_LOG, Block::DARK_OAK_LEAVES,
    Block::CACTUS, Block::DEAD_BUSH, Block::SHORT_GRASS, Block::TALL_GRASS,
    Block::FERN, Block::MOSS_CARPET, Block::MUSHROOM_RED, Block::MUSHROOM_BROWN,
    Block::SUGAR_CANE, Block::BAMBOO, Block::VINE,
    Block::GLASS, Block::BRICK, Block::PLANKS,
};
static const int g_selectableCount =
    (int)(sizeof(g_selectableBlocks) / sizeof(g_selectableBlocks[0]));

static const wchar_t* blockNameCN(Block b) {
    switch (b) {
        case Block::STONE:           return L"石头";
        case Block::DEEPSLATE:       return L"深板岩";
        case Block::TUFF:            return L"凝灰岩";
        case Block::CALCITE:         return L"方钙石";
        case Block::ANDESITE:        return L"安山岩";
        case Block::DIORITE:         return L"闪长岩";
        case Block::GRANITE:         return L"花岗岩";
        case Block::DIRT:            return L"泥土";
        case Block::GRASS:           return L"草方块";
        case Block::PODZOL:          return L"灰化土";
        case Block::MYCELIUM:        return L"菌丝体";
        case Block::MUD:             return L"泥巴";
        case Block::SAND:            return L"沙子";
        case Block::RED_SAND:        return L"红沙";
        case Block::GRAVEL:          return L"沙砾";
        case Block::CLAY:            return L"黏土";
        case Block::SANDSTONE:       return L"砂岩";
        case Block::RED_SANDSTONE:   return L"红砂岩";
        case Block::TERRACOTTA:      return L"陶瓦";
        case Block::SNOW_BLOCK:      return L"雪块";
        case Block::ICE:             return L"冰";
        case Block::PACKED_ICE:      return L"浮冰";
        case Block::BLUE_ICE:        return L"蓝冰";
        case Block::WATER:           return L"水";
        case Block::LAVA:            return L"岩浆";
        case Block::COAL_ORE:        return L"煤矿石";
        case Block::IRON_ORE:        return L"铁矿石";
        case Block::COPPER_ORE:      return L"铜矿石";
        case Block::GOLD_ORE:        return L"金矿石";
        case Block::REDSTONE_ORE:    return L"红石矿石";
        case Block::LAPIS_ORE:       return L"青金石矿石";
        case Block::DIAMOND_ORE:     return L"钻石矿石";
        case Block::EMERALD_ORE:     return L"绿宝石矿石";
        case Block::OAK_LOG:         return L"橡木原木";
        case Block::OAK_LEAVES:      return L"橡树树叶";
        case Block::SPRUCE_LOG:      return L"云杉原木";
        case Block::SPRUCE_LEAVES:   return L"云杉树叶";
        case Block::BIRCH_LOG:       return L"白桦原木";
        case Block::BIRCH_LEAVES:    return L"白桦树叶";
        case Block::JUNGLE_LOG:      return L"丛林原木";
        case Block::JUNGLE_LEAVES:   return L"丛林树叶";
        case Block::ACACIA_LOG:      return L"金合欢原木";
        case Block::ACACIA_LEAVES:   return L"金合欢树叶";
        case Block::DARK_OAK_LOG:    return L"深色橡木原木";
        case Block::DARK_OAK_LEAVES: return L"深色橡木树叶";
        case Block::CACTUS:          return L"仙人掌";
        case Block::DEAD_BUSH:       return L"枯萎的灌木";
        case Block::SHORT_GRASS:     return L"短草";
        case Block::TALL_GRASS:      return L"高草";
        case Block::FERN:            return L"蕨";
        case Block::MOSS_CARPET:     return L"苔藓地毯";
        case Block::MUSHROOM_RED:    return L"红色蘑菇";
        case Block::MUSHROOM_BROWN:  return L"棕色蘑菇";
        case Block::SUGAR_CANE:      return L"甘蔗";
        case Block::BAMBOO:          return L"竹子";
        case Block::VINE:            return L"藤蔓";
        case Block::GLASS:           return L"玻璃";
        case Block::BRICK:           return L"砖块";
        case Block::PLANKS:          return L"木板";
    }
    return L"?";
}

// ============================================================
// Section 3. 噪声
// ============================================================
inline uint32_t hashU32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
inline uint32_t hash3(int x, int y, int z, uint32_t seed) {
    uint32_t h = seed;
    h = hashU32(h ^ (uint32_t)x * 374761393u);
    h = hashU32(h ^ (uint32_t)y * 668265263u);
    h = hashU32(h ^ (uint32_t)z * 2147483647u);
    return h;
}
inline float hashToFloat(uint32_t h) { return (h & 0xFFFFFF) / (float)0x1000000; }
inline float rand01_3(int x, int y, int z, uint32_t seed) {
    return hashToFloat(hash3(x, y, z, seed));
}

class Noise2D {
    uint32_t seed;
public:
    explicit Noise2D(uint32_t s = 0) : seed(s) {}
    void reseed(uint32_t s) { seed = s; }
    float sample(float x, float z) const {
        int xi = (int)floorf(x), zi = (int)floorf(z);
        float xf = x - xi, zf = z - zi;
        float u = xf*xf*(3-2*xf);
        float v = zf*zf*(3-2*zf);
        float c00 = rand01_3(xi, 0, zi, seed);
        float c10 = rand01_3(xi+1, 0, zi, seed);
        float c01 = rand01_3(xi, 0, zi+1, seed);
        float c11 = rand01_3(xi+1, 0, zi+1, seed);
        float x00 = c00 + (c10-c00)*u;
        float x01 = c01 + (c11-c01)*u;
        return x00 + (x01-x00)*v;
    }
    float fbm(float x, float z, int oct, float lac = 2.0f, float gain = 0.5f) const {
        float sum=0, amp=1, freq=1, norm=0;
        for (int i = 0; i < oct; i++) {
            sum += sample(x*freq, z*freq) * amp;
            norm += amp; amp *= gain; freq *= lac;
        }
        return sum / norm;
    }
    float ridged(float x, float z, int oct) const {
        float sum=0, amp=1, freq=1, norm=0;
        for (int i = 0; i < oct; i++) {
            float n = 1.0f - fabsf(sample(x*freq, z*freq)*2.0f - 1.0f);
            sum += n*n*amp; norm += amp; amp *= 0.5f; freq *= 2.0f;
        }
        return sum / norm;
    }
    void domainWarp(float& x, float& z, float strength) const {
        float wx = sample(x*0.5f + 17.3f, z*0.5f + 41.9f)*2.0f - 1.0f;
        float wz = sample(x*0.5f - 23.1f, z*0.5f + 7.7f)*2.0f - 1.0f;
        x += wx * strength;
        z += wz * strength;
    }
};

class Noise3D {
    uint32_t seed;
public:
    explicit Noise3D(uint32_t s = 0) : seed(s) {}
    void reseed(uint32_t s) { seed = s; }
    float sample(float x, float y, float z) const {
        int xi = (int)floorf(x), yi = (int)floorf(y), zi = (int)floorf(z);
        float xf = x - xi, yf = y - yi, zf = z - zi;
        float u = xf*xf*(3-2*xf);
        float v = yf*yf*(3-2*yf);
        float w = zf*zf*(3-2*zf);
        auto L = [](float a, float b, float t){ return a+(b-a)*t; };
        float c000 = rand01_3(xi,   yi,   zi,   seed);
        float c100 = rand01_3(xi+1, yi,   zi,   seed);
        float c010 = rand01_3(xi,   yi+1, zi,   seed);
        float c110 = rand01_3(xi+1, yi+1, zi,   seed);
        float c001 = rand01_3(xi,   yi,   zi+1, seed);
        float c101 = rand01_3(xi+1, yi,   zi+1, seed);
        float c011 = rand01_3(xi,   yi+1, zi+1, seed);
        float c111 = rand01_3(xi+1, yi+1, zi+1, seed);
        float x00 = L(c000,c100,u), x10 = L(c010,c110,u);
        float x01 = L(c001,c101,u), x11 = L(c011,c111,u);
        return L(L(x00,x10,v), L(x01,x11,v), w);
    }
    float fbm(float x, float y, float z, int oct) const {
        float sum=0, amp=1, freq=1, norm=0;
        for (int i = 0; i < oct; i++) {
            sum += sample(x*freq, y*freq, z*freq) * amp;
            norm += amp; amp *= 0.5f; freq *= 2.0f;
        }
        return sum / norm;
    }
};

class Rng {
    uint64_t s;
public:
    explicit Rng(uint64_t seed) : s(seed ? seed : 0x9E3779B97F4A7C15ULL) {
        for (int i = 0; i < 12; i++) next();
    }
    inline uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    inline int range(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + (int)(next() % (uint64_t)(hi - lo + 1));
    }
    inline float f01() { return (next() >> 40) * (1.0f / (1 << 24)); }
};

// ============================================================
// Section 4. 生物群系
// ============================================================
enum class Biome : uint8_t {
    OCEAN, DEEP_OCEAN, WARM_OCEAN, FROZEN_OCEAN,
    RIVER, FROZEN_RIVER, BEACH, SNOWY_BEACH, STONY_SHORE,
    PLAINS, SUNFLOWER_PLAINS, SNOWY_PLAINS,
    FOREST, FLOWER_FOREST, BIRCH_FOREST, DARK_FOREST,
    TAIGA, SNOWY_TAIGA, OLD_GROWTH_TAIGA,
    JUNGLE, SPARSE_JUNGLE, BAMBOO_JUNGLE,
    DESERT, SAVANNA, SAVANNA_PLATEAU, WINDSWEPT_SAVANNA,
    BADLANDS, ERODED_BADLANDS, WOODED_BADLANDS,
    SWAMP, MANGROVE_SWAMP,
    MOUNTAINS, SNOWY_MOUNTAINS, STONY_PEAKS,
    MEADOW, GROVE, SNOWY_SLOPES, JAGGED_PEAKS, FROZEN_PEAKS,
    MUSHROOM_FIELDS,
    COUNT
};

struct BiomeProfile {
    Block surface, subsurface, underwater;
    int baseHeight, heightVariation;
    bool snowy, forest, ocean, mountain;
};

static BiomeProfile biomeProfile(Biome b) {
    switch (b) {
        case Biome::OCEAN:            return {Block::GRAVEL, Block::SAND, Block::GRAVEL, 38, 3, false, false, true, false};
        case Biome::DEEP_OCEAN:       return {Block::GRAVEL, Block::SAND, Block::GRAVEL, 26, 4, false, false, true, false};
        case Biome::WARM_OCEAN:       return {Block::SAND, Block::SAND, Block::SAND, 42, 3, false, false, true, false};
        case Biome::FROZEN_OCEAN:     return {Block::GRAVEL, Block::SAND, Block::GRAVEL, 38, 3, true, false, true, false};
        case Biome::RIVER:            return {Block::SAND, Block::SAND, Block::SAND, 56, 2, false, false, false, false};
        case Biome::FROZEN_RIVER:     return {Block::SAND, Block::SAND, Block::GRAVEL, 56, 2, true, false, false, false};
        case Biome::BEACH:            return {Block::SAND, Block::SAND, Block::SAND, 66, 1, false, false, false, false};
        case Biome::SNOWY_BEACH:      return {Block::SNOW_BLOCK, Block::SAND, Block::SAND, 66, 1, true, false, false, false};
        case Biome::STONY_SHORE:      return {Block::STONE, Block::STONE, Block::GRAVEL, 66, 3, false, false, false, false};
        case Biome::PLAINS:           return {Block::GRASS, Block::DIRT, Block::DIRT, 72, 3, false, false, false, false};
        case Biome::SUNFLOWER_PLAINS: return {Block::GRASS, Block::DIRT, Block::DIRT, 72, 3, false, false, false, false};
        case Biome::SNOWY_PLAINS:     return {Block::SNOW_BLOCK, Block::DIRT, Block::DIRT, 72, 3, true, false, false, false};
        case Biome::FOREST:           return {Block::GRASS, Block::DIRT, Block::DIRT, 75, 5, false, true, false, false};
        case Biome::FLOWER_FOREST:    return {Block::GRASS, Block::DIRT, Block::DIRT, 75, 5, false, true, false, false};
        case Biome::BIRCH_FOREST:     return {Block::GRASS, Block::DIRT, Block::DIRT, 75, 5, false, true, false, false};
        case Biome::DARK_FOREST:      return {Block::GRASS, Block::DIRT, Block::DIRT, 74, 5, false, true, false, false};
        case Biome::TAIGA:            return {Block::GRASS, Block::DIRT, Block::DIRT, 77, 7, false, true, false, false};
        case Biome::SNOWY_TAIGA:      return {Block::SNOW_BLOCK, Block::DIRT, Block::DIRT, 77, 7, true, true, false, false};
        case Biome::OLD_GROWTH_TAIGA: return {Block::PODZOL, Block::DIRT, Block::DIRT, 77, 7, false, true, false, false};
        case Biome::JUNGLE:           return {Block::GRASS, Block::DIRT, Block::DIRT, 78, 8, false, true, false, false};
        case Biome::SPARSE_JUNGLE:    return {Block::GRASS, Block::DIRT, Block::DIRT, 76, 7, false, true, false, false};
        case Biome::BAMBOO_JUNGLE:    return {Block::GRASS, Block::DIRT, Block::DIRT, 76, 6, false, true, false, false};
        case Biome::DESERT:           return {Block::SAND, Block::SANDSTONE, Block::SAND, 72, 4, false, false, false, false};
        case Biome::SAVANNA:          return {Block::GRASS, Block::DIRT, Block::DIRT, 75, 5, false, false, false, false};
        case Biome::SAVANNA_PLATEAU:  return {Block::GRASS, Block::DIRT, Block::DIRT, 79, 7, false, false, false, false};
        case Biome::WINDSWEPT_SAVANNA:return {Block::GRASS, Block::DIRT, Block::DIRT, 82, 10, false, false, false, false};
        case Biome::BADLANDS:         return {Block::RED_SAND, Block::TERRACOTTA, Block::RED_SAND, 75, 10, false, false, false, false};
        case Biome::ERODED_BADLANDS:  return {Block::RED_SAND, Block::TERRACOTTA, Block::RED_SAND, 77, 14, false, false, false, false};
        case Biome::WOODED_BADLANDS:  return {Block::RED_SAND, Block::TERRACOTTA, Block::RED_SAND, 77, 10, false, true, false, false};
        case Biome::SWAMP:            return {Block::GRASS, Block::DIRT, Block::CLAY, 64, 2, false, false, false, false};
        case Biome::MANGROVE_SWAMP:   return {Block::MUD, Block::MUD, Block::CLAY, 64, 2, false, false, false, false};
        case Biome::MOUNTAINS:        return {Block::GRASS, Block::DIRT, Block::DIRT, 85, 14, false, false, false, true};
        case Biome::SNOWY_MOUNTAINS:  return {Block::SNOW_BLOCK, Block::DIRT, Block::DIRT, 88, 14, true, false, false, true};
        case Biome::STONY_PEAKS:      return {Block::STONE, Block::STONE, Block::GRAVEL, 100, 20, false, false, false, true};
        case Biome::MEADOW:           return {Block::GRASS, Block::DIRT, Block::DIRT, 95, 12, false, false, false, true};
        case Biome::GROVE:            return {Block::SNOW_BLOCK, Block::DIRT, Block::DIRT, 95, 14, true, true, false, true};
        case Biome::SNOWY_SLOPES:     return {Block::SNOW_BLOCK, Block::DIRT, Block::DIRT, 100, 18, true, false, false, true};
        case Biome::JAGGED_PEAKS:     return {Block::STONE, Block::STONE, Block::STONE, 108, 24, true, false, false, true};
        case Biome::FROZEN_PEAKS:     return {Block::PACKED_ICE, Block::STONE, Block::STONE, 108, 24, true, false, false, true};
        case Biome::MUSHROOM_FIELDS:  return {Block::MYCELIUM, Block::DIRT, Block::DIRT, 74, 6, false, false, false, false};
    }
    return {Block::GRASS, Block::DIRT, Block::DIRT, 72, 3, false, false, false, false};
}

struct Climate {
    float temperature, humidity, continentalness, erosion, weirdness;
};

static inline float widen01(float v, float scale) {
    float s = (v - 0.5f) * scale + 0.5f;
    if (s < 0.0f) s = 0.0f;
    if (s > 1.0f) s = 1.0f;
    return s;
}

static Biome selectBiome(const Climate& c) {
    if (c.continentalness < 0.12f) {
        if (c.continentalness < 0.05f) return Biome::DEEP_OCEAN;
        if (c.temperature < 0.15f)     return Biome::FROZEN_OCEAN;
        if (c.temperature > 0.72f)     return Biome::WARM_OCEAN;
        return Biome::OCEAN;
    }
    if (c.continentalness < 0.20f) {
        if (c.temperature < 0.15f) return Biome::SNOWY_BEACH;
        if (c.erosion > 0.72f)     return Biome::STONY_SHORE;
        return Biome::BEACH;
    }
    if (c.weirdness > 0.90f && c.continentalness < 0.35f)
        return (c.temperature < 0.15f) ? Biome::FROZEN_RIVER : Biome::RIVER;
    if (c.erosion > 0.62f && c.continentalness > 0.42f) {
        if (c.temperature < 0.1f) {
            if (c.erosion > 0.94f) return Biome::JAGGED_PEAKS;
            if (c.erosion > 0.88f) return Biome::FROZEN_PEAKS;
            return Biome::SNOWY_MOUNTAINS;
        }
        if (c.erosion > 0.94f) return Biome::STONY_PEAKS;
        if (c.temperature < 0.4f) return Biome::GROVE;
        return Biome::MOUNTAINS;
    }
    if (c.erosion > 0.75f && c.temperature > 0.35f && c.temperature < 0.6f)
        return Biome::MEADOW;
    if (c.temperature < 0.15f) {
        if (c.humidity > 0.6f) return Biome::SNOWY_TAIGA;
        return Biome::SNOWY_PLAINS;
    }
    if (c.temperature < 0.35f) {
        if (c.humidity > 0.7f) return Biome::OLD_GROWTH_TAIGA;
        if (c.humidity > 0.5f) return Biome::TAIGA;
        if (c.continentalness > 0.7f) return Biome::WINDSWEPT_SAVANNA;
        return Biome::PLAINS;
    }
    if (c.temperature < 0.65f) {
        if (c.humidity > 0.75f) return Biome::DARK_FOREST;
        if (c.humidity > 0.55f) return Biome::BIRCH_FOREST;
        if (c.humidity > 0.4f)  return Biome::FOREST;
        return Biome::PLAINS;
    }
    if (c.temperature < 0.8f) {
        if (c.humidity > 0.7f) return Biome::SWAMP;
        if (c.humidity > 0.5f) return Biome::JUNGLE;
        if (c.humidity > 0.3f) return Biome::SAVANNA;
        return Biome::PLAINS;
    }
    if (c.humidity > 0.75f) return Biome::JUNGLE;
    if (c.humidity > 0.5f)  return Biome::BAMBOO_JUNGLE;
    if (c.humidity > 0.3f)  return Biome::SAVANNA_PLATEAU;
    if (c.erosion < 0.4f)   return Biome::ERODED_BADLANDS;
    return Biome::DESERT;
}

// ============================================================
// Section 5. 全局状态
// ============================================================
namespace G {

struct ChunkData {
    vector<uint8_t> blocks;
    vector<uint8_t> biomes;
    vector<uint8_t> lightMap; // ★ 加上这一行
    atomic<bool>    dirty{false};

    ChunkData() : blocks(CHUNK_BLOCK_COUNT, (uint8_t)Block::AIR),
                  biomes(CHUNK_BIOME_COUNT, (uint8_t)Biome::PLAINS),
                  lightMap(CHUNK_BLOCK_COUNT, 0) {} // ★ 初始化也要加上
};

struct LightNode {
    int x, y, z; // 世界坐标
    uint8_t light; // 光照强度
};
std::queue<LightNode> lightQueue;

unordered_map<uint64_t, shared_ptr<ChunkData>> chunks;
mutex chunksMutex;

uint64_t seed = 0;
Noise2D nTemp, nHum, nCont, nEro, nWeird, nDetail, nSpike, nEntry;
Noise3D nCheese, nCheese2;
Noise3D nSpag,   nSpag2;
Noise3D nNoodle, nNoodle2;
Noise3D nAquifer, nLava, nRough;


XMFLOAT3 camPos = XMFLOAT3(0.5f, 200.0f, 0.5f);
float    yaw    = 0.78f;
float    pitch  = -0.85f;
bool     keys[256] = {};

bool rightMouseDown = false;
bool leftMouseDown  = false;
bool mouseCaptured  = false;
int  lastMouseX     = 0;
int  lastMouseY     = 0;

int      playerMode = 0;
XMFLOAT3 playerVel  = XMFLOAT3(0,0,0);
bool     onGround   = false;
bool     inWater    = false;

Block    heldBlock      = Block::STONE;
int      heldBlockIndex = 0;
}

inline uint64_t chunkKey(int cx, int cz) {
    return ((uint64_t)(uint32_t)cx << 32) | (uint32_t)cz;
}
inline int toChunk(int wx) { return wx >> 4; }
inline int localChunk(int wx) { return wx & 15; }

inline size_t chunkBlockIndex(int lx, int wy, int lz) {
    return ((size_t)lx * CHUNK_SIZE + lz) * RH + (wy - RY0);
}
inline size_t chunkBiomeIndex(int lx, int lz) {
    return (size_t)lx * CHUNK_SIZE + lz;
}

inline Block getBlock(int wx, int wy, int wz) {
    if (wy < RY0 || wy >= RY1) return Block::AIR;
    int cx = toChunk(wx), cz = toChunk(wz);
    shared_ptr<G::ChunkData> cd;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        auto it = G::chunks.find(chunkKey(cx, cz));
        if (it == G::chunks.end()) return Block::AIR;
        cd = it->second;
    }
    int lx = localChunk(wx), lz = localChunk(wz);
    return (Block)cd->blocks[chunkBlockIndex(lx, wy, lz)];
}

inline void setBlock(int wx, int wy, int wz, Block b) {
    if (wy < RY0 || wy >= RY1) return;
    int cx = toChunk(wx), cz = toChunk(wz);
    shared_ptr<G::ChunkData> cd;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        auto it = G::chunks.find(chunkKey(cx, cz));
        if (it == G::chunks.end()) return;
        cd = it->second;
    }
    int lx = localChunk(wx), lz = localChunk(wz);
    cd->blocks[chunkBlockIndex(lx, wy, lz)] = (uint8_t)b;
    cd->dirty = true;
}

inline Biome getBiome(int wx, int wz) {
    int cx = toChunk(wx), cz = toChunk(wz);
    shared_ptr<G::ChunkData> cd;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        auto it = G::chunks.find(chunkKey(cx, cz));
        if (it == G::chunks.end()) return Biome::PLAINS;
        cd = it->second;
    }
    int lx = localChunk(wx), lz = localChunk(wz);
    return (Biome)cd->biomes[chunkBiomeIndex(lx, lz)];
}

// ============================================================
// Section 6. 世界生成
// ============================================================
struct Tuning {
    int   canyonCount;
    int   canyonSegMin, canyonSegMax;
    float canyonSegLenMin, canyonSegLenMax, canyonTurnAmp;
    float canyonWidthMin, canyonWidthMax;
    int   canyonYTopMin, canyonYTopMax, canyonYBotMin, canyonYBotMax;

    int   tubeCount, tubeLenMin, tubeLenMax;
    float tubeTurnYaw, tubeTurnPitch;
    int   tubeRMin, tubeRMax;
    float tubeBulgeMin, tubeBulgeMax;

    float cheeseFreq;
    float cheeseThreshBase;
    float cheeseThreshDeep;

    float spagWidthShallow;
    float spagWidthDeep;
    float noodleWidthShallow;
    float noodleWidthDeep;

    float spikeFreq1, spikeFreq2, spikeAmp1, spikeAmp2, spikeTh1, spikeTh2;
    float entryFreq, entryThresh;
};
static Tuning g_tuning;

inline uint32_t seed32(uint32_t tag) {
    return (uint32_t)(G::seed ^ ((uint64_t)tag * 0x9E3779B97F4A7C15ULL));
}
inline uint64_t chunkRngSeed(int cx, int cz) {
    return G::seed
         ^ ((uint64_t)cx * 0x9E3779B97F4A7C15ULL)
         ^ ((uint64_t)cz * 0xBF58476D1CE4E5B9ULL);
}

static void reseedAllNoise(uint64_t seed) {
    uint32_t s = (uint32_t)(seed ^ (seed >> 32));
    G::nTemp   .reseed(s ^ 0x1001u);
    G::nHum    .reseed(s ^ 0x1002u);
    G::nCont   .reseed(s ^ 0x1003u);
    G::nEro    .reseed(s ^ 0x1004u);
    G::nWeird  .reseed(s ^ 0x1005u);
    G::nDetail .reseed(s ^ 0x1006u);
    G::nSpike  .reseed(s ^ 0x1007u);
    G::nEntry  .reseed(s ^ 0x1008u);
    G::nCheese .reseed(s ^ 0x2001u);
    G::nCheese2.reseed(s ^ 0x2101u);
    G::nSpag   .reseed(s ^ 0x2002u);
    G::nSpag2  .reseed(s ^ 0x2102u);
    G::nNoodle .reseed(s ^ 0x2003u);
    G::nNoodle2.reseed(s ^ 0x2103u);
    G::nAquifer.reseed(s ^ 0x3001u);
    G::nLava   .reseed(s ^ 0x3002u);
    G::nRough .reseed(s ^ 0x3003u);

}

static void rollTuning(uint64_t seed) {
    Rng rng(seed ^ 0xA1B2C3D4E5F60718ULL);
    Tuning& t = g_tuning;

    int roll = rng.range(0, 99);
    if      (roll < 12) t.canyonCount = 0;
    else if (roll < 30) t.canyonCount = rng.range(1, 2);
    else if (roll < 62) t.canyonCount = rng.range(3, 5);
    else if (roll < 85) t.canyonCount = rng.range(6, 8);
    else                t.canyonCount = rng.range(9, 12);

    t.canyonSegMin = rng.range(3, 7);
    t.canyonSegMax = rng.range(8, 20);
    if (t.canyonSegMax <= t.canyonSegMin) t.canyonSegMax = t.canyonSegMin + 1;

    t.canyonSegLenMin = (float)rng.range(15, 30);
    t.canyonSegLenMax = (float)rng.range(40, 75);
    if (t.canyonSegLenMax <= t.canyonSegLenMin) t.canyonSegLenMax = t.canyonSegLenMin + 5.0f;

    t.canyonTurnAmp = 0.25f + rng.f01() * 0.65f;

    t.canyonWidthMin = (float)rng.range(3, 5);
    t.canyonWidthMax = (float)rng.range(6, 10);
    if (t.canyonWidthMax <= t.canyonWidthMin) t.canyonWidthMax = t.canyonWidthMin + 1.0f;

    t.canyonYTopMin = rng.range(80, 95);
    t.canyonYTopMax = rng.range(105, 125);
    if (t.canyonYTopMax <= t.canyonYTopMin) t.canyonYTopMax = t.canyonYTopMin + 5;

    t.canyonYBotMin = rng.range(4, 15);
    t.canyonYBotMax = rng.range(18, 35);
    if (t.canyonYBotMax <= t.canyonYBotMin) t.canyonYBotMax = t.canyonYBotMin + 3;

    t.tubeCount = rng.range(150, 350);
    t.tubeLenMin = rng.range(50, 100);
    t.tubeLenMax = rng.range(160, 320);
    if (t.tubeLenMax <= t.tubeLenMin) t.tubeLenMax = t.tubeLenMin + 40;
    t.tubeTurnYaw   = 0.12f + rng.f01() * 0.35f;
    t.tubeTurnPitch = 0.05f + rng.f01() * 0.15f;
    t.tubeRMin = 1;
    t.tubeRMax = rng.range(2, 4);
    if (t.tubeRMax <= t.tubeRMin) t.tubeRMax = t.tubeRMin + 1;
    t.tubeBulgeMin = 0.20f + rng.f01() * 0.20f;
    t.tubeBulgeMax = 0.80f + rng.f01() * 0.20f;
    if (t.tubeBulgeMax <= t.tubeBulgeMin) t.tubeBulgeMax = t.tubeBulgeMin + 0.1f;

    t.cheeseFreq = 0.007f + rng.f01() * 0.004f;
    t.cheeseThreshBase = 0.20f + rng.f01() * 0.06f;
    t.cheeseThreshDeep = 0.28f + rng.f01() * 0.06f;

    t.spagWidthShallow = 0.003f + rng.f01() * 0.003f;
    t.spagWidthDeep    = 0.010f + rng.f01() * 0.008f;
    t.noodleWidthShallow = 0.0015f + rng.f01() * 0.0015f;
    t.noodleWidthDeep    = 0.004f  + rng.f01() * 0.004f;

    t.spikeFreq1 = 0.0050f + rng.f01() * 0.0050f;
    t.spikeFreq2 = 0.0150f + rng.f01() * 0.0100f;
    t.spikeAmp1  = 30.0f  + rng.f01() * 25.0f;
    t.spikeAmp2  = 10.0f  + rng.f01() *  8.0f;
    t.spikeTh1   = 0.60f  + rng.f01() * 0.15f;
    t.spikeTh2   = 0.62f  + rng.f01() * 0.16f;

    t.entryFreq = 0.012f + rng.f01() * 0.008f;
    t.entryThresh = 0.72f + rng.f01() * 0.08f;

    // ===== 应用 Mod 地形覆盖 =====
    if (g_modSettings.loaded) {
        // 修改整体地形幅度
        t.spikeAmp1 *= g_modSettings.noiseAmplitude;
        t.spikeAmp2 *= g_modSettings.noiseAmplitude;
        
        // 如果开启了平坦模式
        if (g_modSettings.flatMode) {
            t.canyonCount = 0; // 没峡谷
            t.tubeCount = 0;   // 没矿洞
        }
    }
}

struct Pt2 { float x, z; };
struct CanyonPath {
    vector<Pt2> nodes;
    float halfWidth;
    int   yTop, yBottom;
    float minX, maxX, minZ, maxZ;
};
static vector<CanyonPath> g_canyons;
static const int CANYON_WORLD_HALF = 8192;

static void generateCanyons(uint64_t seed) {
    g_canyons.clear();
    Rng rng(seed ^ 0xC4A70ULL);
    Tuning& t = g_tuning;

    for (int i = 0; i < t.canyonCount * 32; i++) {
        CanyonPath c;
        c.halfWidth = t.canyonWidthMin + rng.f01() * (t.canyonWidthMax - t.canyonWidthMin);
        int yTop    = rng.range(t.canyonYTopMin, t.canyonYTopMax);
        int yBottom = rng.range(t.canyonYBotMin, t.canyonYBotMax);
        if (yBottom >= yTop) yBottom = yTop - 20;
        c.yTop    = yTop;
        c.yBottom = yBottom;

        float cx = (rng.f01() * 2.0f - 1.0f) * CANYON_WORLD_HALF;
        float cz = (rng.f01() * 2.0f - 1.0f) * CANYON_WORLD_HALF;
        float ang = rng.f01() * 6.2831853f;
        int   segs = rng.range(t.canyonSegMin, t.canyonSegMax);

        float minX = cx, maxX = cx, minZ = cz, maxZ = cz;
        c.nodes.push_back({cx, cz});
        for (int s = 0; s < segs; s++) {
            ang += (rng.f01() - 0.5f) * 2.0f * t.canyonTurnAmp;
            float segLen = t.canyonSegLenMin + rng.f01() * (t.canyonSegLenMax - t.canyonSegLenMin);
            cx += cosf(ang) * segLen;
            cz += sinf(ang) * segLen;
            c.nodes.push_back({cx, cz});
            minX = min(minX, cx); maxX = max(maxX, cx);
            minZ = min(minZ, cz); maxZ = max(maxZ, cz);
        }

        c.minX = minX - c.halfWidth - 2;
        c.maxX = maxX + c.halfWidth + 2;
        c.minZ = minZ - c.halfWidth - 2;
        c.maxZ = maxZ + c.halfWidth + 2;

        g_canyons.push_back(c);
    }
    printf("[GEN] %d canyons.\n", (int)g_canyons.size());
}

inline bool inCanyon(int x, int y, int z) {
    for (auto& c : g_canyons) {
        if (x < c.minX || x > c.maxX || z < c.minZ || z > c.maxZ) continue;
        if (y > c.yTop || y < c.yBottom) continue;

        int N = (int)c.nodes.size();
        if (N < 2) continue;

        float fx = (float)x + 0.5f, fz = (float)z + 0.5f;
        float bestD2 = 1e30f, bestU = 0.0f;

        for (int i = 0; i + 1 < N; i++) {
            float ax = c.nodes[i].x, az = c.nodes[i].z;
            float bx = c.nodes[i+1].x, bz = c.nodes[i+1].z;
            float ex = bx - ax, ez = bz - az;
            float len2 = ex*ex + ez*ez;
            if (len2 < 1e-6f) continue;
            float u = ((fx - ax)*ex + (fz - az)*ez) / len2;
            if (u < 0) u = 0; if (u > 1) u = 1;
            float px = ax + ex*u, pz = az + ez*u;
            float dx = fx - px, dz = fz - pz;
            float d2 = dx*dx + dz*dz;
            if (d2 < bestD2) { bestD2 = d2; bestU = ((float)i + u) / (float)(N - 1); }
        }

        float frac = (float)(c.yTop - y) / (float)(c.yTop - c.yBottom);
        float w = c.halfWidth * (1.0f - frac * 0.55f);
        float ef1 = bestU / 0.15f, ef2 = (1.0f - bestU) / 0.15f;
        float endFade = ef1 < ef2 ? ef1 : ef2;
        if (endFade > 1.0f) endFade = 1.0f;
        float ww = w * endFade;
        if (bestD2 <= ww * ww) return true;
    }
    return false;
}

struct CarverTube {
    vector<XMFLOAT3> points;
    vector<uint8_t>  radii;
    float minX, maxX, minY, maxY, minZ, maxZ;
};
static vector<CarverTube> g_tubes;

static void generateTubes(uint64_t seed) {
    g_tubes.clear();
    Rng rng(seed ^ 0xCA5E7B0ULL);
    Tuning& t = g_tuning;

    int total = 8000;
    for (int i = 0; i < total; i++) {
        CarverTube tb;
        float fx = (rng.f01() * 2.0f - 1.0f) * CANYON_WORLD_HALF;
        float fz = (rng.f01() * 2.0f - 1.0f) * CANYON_WORLD_HALF;
        float fy = (float)rng.range(RY0 + 8, 48);
        float yaw   = rng.f01() * 6.2831853f;
        float pitch = (rng.f01() - 0.5f) * 0.6f;

        int len  = rng.range(t.tubeLenMin, t.tubeLenMax);
        int rMax = rng.range(t.tubeRMin, t.tubeRMax);

        tb.minX = tb.maxX = fx;
        tb.minY = tb.maxY = fy;
        tb.minZ = tb.maxZ = fz;

        for (int step = 0; step < len; step++) {
            tb.points.push_back(XMFLOAT3(fx, fy, fz));
            float tt = (float)step / (float)len;
            float bulge = 1.0f - fabsf(tt * 2.0f - 1.0f);
            float rScaled = t.tubeBulgeMin + (t.tubeBulgeMax - t.tubeBulgeMin) * bulge;
            int r = max(t.tubeRMin, (int)(rMax * rScaled + 0.5f));
            tb.radii.push_back((uint8_t)r);

            float cp = cosf(pitch);
            float dx = cosf(yaw) * cp, dy = sinf(pitch), dz = sinf(yaw) * cp;

            yaw   += (rng.f01() - 0.5f) * 2.0f * t.tubeTurnYaw;
            pitch += (rng.f01() - 0.5f) * 2.0f * t.tubeTurnPitch;
            if (pitch >  0.7f) pitch =  0.7f;
            if (pitch < -0.7f) pitch = -0.7f;

            fx += dx; fy += dy; fz += dz;
            if (fy <= (float)(RY0 + 3)) { fy = (float)(RY0 + 3); pitch = fabsf(pitch) * 0.8f; }
            if (fy >= 52.0f)            { fy = 52.0f;            pitch = -fabsf(pitch) * 0.8f; }

            tb.minX = min(tb.minX, fx); tb.maxX = max(tb.maxX, fx);
            tb.minY = min(tb.minY, fy); tb.maxY = max(tb.maxY, fy);
            tb.minZ = min(tb.minZ, fz); tb.maxZ = max(tb.maxZ, fz);
        }
        g_tubes.push_back(std::move(tb));
    }
    printf("[GEN] %d tubes.\n", (int)g_tubes.size());
}

static void computeChunkHeight(int cx, int cz, float* out) {
    const int EXT = 4;
    const int W = CHUNK_SIZE + 2 * EXT;

    for (int ez = 0; ez < W; ez++) for (int ex = 0; ex < W; ex++) {
        int wx = cx * CHUNK_SIZE - EXT + ex;
        int wz = cz * CHUNK_SIZE - EXT + ez;

        float wxF = (float)wx, wzF = (float)wz;
        G::nWeird.domainWarp(wxF, wzF, 20.0f);

        Climate c;
        c.temperature     = widen01(G::nTemp.fbm(wxF*0.0050f, wzF*0.0050f, 4), 2.8f);
        c.humidity        = widen01(G::nHum.fbm(wxF*0.0060f + 100.0f, wzF*0.0060f + 50.0f, 4), 2.8f);
        c.continentalness = widen01(G::nCont.fbm(wxF*0.0060f + 200.0f, wzF*0.0060f + 150.0f, 4), 2.8f);
        c.erosion         = widen01(G::nEro.fbm(wxF*0.0080f, wzF*0.0080f, 3), 2.8f);
        c.weirdness       = widen01(G::nWeird.fbm(wxF*0.0100f, wzF*0.0100f, 2), 2.5f);

        Biome b = selectBiome(c);
        BiomeProfile p = biomeProfile(b);

        float macroRidge = G::nEro.ridged(wxF*0.02f, wzF*0.02f, 4);
        float mesoHills  = G::nDetail.fbm(wxF*0.06f, wzF*0.06f, 4);
        float microBumps = G::nDetail.fbm(wxF*0.25f, wzF*0.25f, 3);

        float h = (float)p.baseHeight
                + (mesoHills - 0.5f) * 2.0f * p.heightVariation
                + (microBumps - 0.5f) * 4.0f;
        if (p.mountain) h += macroRidge * 18.0f;

        if (p.mountain) {
            float s1 = G::nSpike.ridged(wxF * g_tuning.spikeFreq1, wzF * g_tuning.spikeFreq1, 3);
            float tt1 = (s1 - g_tuning.spikeTh1) / max(1e-6f, 1.0f - g_tuning.spikeTh1);
            tt1 = max(0.0f, min(1.0f, tt1));
            tt1 = tt1 * tt1 * (3.0f - 2.0f * tt1);

            float s2 = G::nSpike.ridged(wxF * g_tuning.spikeFreq2 + 500.0f,
                                         wzF * g_tuning.spikeFreq2 + 500.0f, 2);
            float tt2 = (s2 - g_tuning.spikeTh2) / max(1e-6f, 1.0f - g_tuning.spikeTh2);
            tt2 = max(0.0f, min(1.0f, tt2));
            tt2 = tt2 * tt2 * (3.0f - 2.0f * tt2);

            h += tt1 * g_tuning.spikeAmp1 + tt2 * g_tuning.spikeAmp2;
        }

        // 只有在“原有高度限制”或非平原/陆地群系时，才强制把坑填平到海平面
        if ((!g_modSettings.loaded || !g_modSettings.noHeightLimit)
            && !p.ocean && b != Biome::RIVER && b != Biome::FROZEN_RIVER
            && b != Biome::BEACH && b != Biome::SNOWY_BEACH && b != Biome::STONY_SHORE) {
            float minH = (float)(SEA_LEVEL + 1);
            if (h < minH) {
                float diff = minH - h;
                float t = diff / 20.0f;
                if (t > 1.0f) t = 1.0f;
                h = h + diff * t;
            }
        }

        out[ez * W + ex] = h;
    }

    static thread_local vector<float> tmp;
    tmp.assign(W * W, 0.0f);
    for (int iter = 0; iter < 4; iter++) {
        for (int z = 0; z < W; z++) for (int x = 0; x < W; x++) {
            float sum = 0; int wsum = 0;
            for (int dz = -4; dz <= 4; dz++) for (int dx = -4; dx <= 4; dx++) {
                int qx = x + dx, qz = z + dz;
                if (qx < 0 || qx >= W || qz < 0 || qz >= W) continue;
                int w = 5 - (abs(dx) + abs(dz));
                if (w <= 0) continue;
                sum += out[qz * W + qx] * (float)w;
                wsum += w;
            }
            tmp[z * W + x] = sum / (float)wsum;
        }
        memcpy(out, tmp.data(), sizeof(float) * W * W);
    }
}


// ============================================================
// 核心：体素光照 BFS 传播（类似 MC Java 版）
// ============================================================
// ============================================================
// 体素光照 BFS（改良版）
// 语义：lightMap 只记录透明格里的光；不透明格恒 0。
//       面亮度在建模时读相邻透明格，崖壁/洞壁不再莫名发黑。
// ============================================================
static void CalculateLightBFS(G::ChunkData& cd, int cx, int cz) {
    (void)cx; (void)cz; // 按区块独立计算；区块边界由 getLight 采样邻居解决
    std::fill(cd.lightMap.begin(), cd.lightMap.end(), (uint8_t)0);

    // ---------- 1. 天光：逐列从上往下，遇到第一个不透明方块就停 ----------
    int colTop[CHUNK_SIZE][CHUNK_SIZE];
    int maxTop = RY0 - 1;
    for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        for (int lz = 0; lz < CHUNK_SIZE; lz++) {
            int sky = 15;
            int top = RY0 - 1;
            for (int y = RY1 - 1; y >= RY0; y--) {
                size_t idx = chunkBlockIndex(lx, y, lz);
                Block b = (Block)cd.blocks[idx];
                if (!isTransparent(b)) { top = y; break; } // 下方保持 0，洞穴靠 BFS
                if (b == Block::WATER) sky = std::max(0, sky - 2);
                cd.lightMap[idx] = (uint8_t)sky;
            }
            colTop[lx][lz] = top;
            if (top > maxTop) maxTop = top;
        }
    }

    std::queue<std::array<int, 4>> q;

    // ---------- 2. 岩浆光源 ----------
    for (int lx = 0; lx < CHUNK_SIZE; lx++)
        for (int lz = 0; lz < CHUNK_SIZE; lz++)
            for (int y = RY0; y < RY1; y++) {
                size_t idx = chunkBlockIndex(lx, y, lz);
                if (cd.blocks[idx] == (uint8_t)Block::LAVA) {
                    cd.lightMap[idx] = 15;
                    q.push({lx, y, lz, 15});
                }
            }

    const int dirs[6][3] = {
        {0,1,0},{0,-1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}
    };

    // ---------- 3. 只把“能照亮更暗邻居”的格子入队 ----------
    // 纯天空区光照均匀，不需要入队，省掉每区块几十万次无效 BFS。
    int seedCeil = std::min(RY1 - 1, std::max(maxTop, SEA_LEVEL) + 1);
    for (int lx = 0; lx < CHUNK_SIZE; lx++)
        for (int lz = 0; lz < CHUNK_SIZE; lz++)
            for (int y = RY0; y <= seedCeil; y++) {
                size_t idx = chunkBlockIndex(lx, y, lz);
                int light = cd.lightMap[idx];
                if (light <= 1) continue;
                if (!isTransparent((Block)cd.blocks[idx])) continue;
                for (int d = 0; d < 6; d++) {
                    int nx = lx + dirs[d][0], ny = y + dirs[d][1], nz = lz + dirs[d][2];
                    if (nx < 0 || nx >= CHUNK_SIZE || nz < 0 || nz >= CHUNK_SIZE) continue;
                    if (ny < RY0 || ny >= RY1) continue;
                    size_t nidx = chunkBlockIndex(nx, ny, nz);
                    Block nb = (Block)cd.blocks[nidx];
                    if (!isTransparent(nb)) continue;
                    int cost = 1 + (nb == Block::WATER ? 1 : 0);
                    if (light - cost > cd.lightMap[nidx]) {
                        q.push({lx, y, lz, light});
                        break;
                    }
                }
            }

    // ---------- 4. BFS 传播 ----------
    while (!q.empty()) {
        auto node = q.front(); q.pop();
        int lx = node[0], y = node[1], lz = node[2], light = node[3];
        if (light != cd.lightMap[chunkBlockIndex(lx, y, lz)]) continue; // 过期节点
        for (int d = 0; d < 6; d++) {
            int nx = lx + dirs[d][0], ny = y + dirs[d][1], nz = lz + dirs[d][2];
            if (nx < 0 || nx >= CHUNK_SIZE || nz < 0 || nz >= CHUNK_SIZE) continue;
            if (ny < RY0 || ny >= RY1) continue;
            size_t nidx = chunkBlockIndex(nx, ny, nz);
            Block nb = (Block)cd.blocks[nidx];
            if (!isTransparent(nb)) continue;
            int newLight = light - 1 - (nb == Block::WATER ? 1 : 0);
            if (newLight > cd.lightMap[nidx]) {
                cd.lightMap[nidx] = (uint8_t)newLight;
                q.push({nx, ny, nz, newLight});
            }
        }
    }
}

// ============================================================
// Section 6.5 ★ 赛博废墟巨构（Cyber Ruin Megastructure）
// ------------------------------------------------------------
// 视觉参考“废墟巨构”：钢铁巨构（Megastructure / Arcology）与工业废墟交织。
// 体块语言：
//   · 百米级方尖碑式巨构，2~3 段退台叠合，像废土中的巨型街区
//   · 外露承重骨架：竖向肋柱 + 水平腰箍，伸出立面 3 格
//   · 蜂巢式窗洞立面，整格窗洞被成片炸穿
//   · 崩塌的锯齿顶部、球形爆破碎口、断头天桥与悬空连廊
//   · 完全没有地面：巨构整体悬浮在虚空里，靠悬空碎块和断桥给出尺度
// 全部体素只用 Block::STONE（灰白混凝土巨构），不掺杂任何其它方块。
// 布局由“街区网格 + 纯哈希函数”决定，不依赖全局表，因此可以无限延伸，
// 相邻区块的接缝也天然吻合。
// ============================================================
namespace CyberRuin {

static const int CELL_PITCH = 104;   // 街区网格间距（世界单位）
static const int BASE_Y     = 24;    // 巨构底部基准高度（下面全是虚空）
static const int WALL       = 3;     // 外壳墙厚
static const int FLOOR_STEP = 14;    // 巨型楼板层高
static const int ORIGIN_R   = 14;    // 出生点避让半径
static const int MAX_HOLES  = 5;     // 每座巨构最多几处爆破碎口

struct Tower {
    int cx, cz;                      // 中心
    int y0;                          // 主体起点（埋在地坪以下）
    int segCount;                    // 退台段数 1~3
    int top[3];                      // 每段顶面高度
    int hxSeg[3], hzSeg[3];          // 每段外沿半宽
    int coreHalf;                    // 核心筒半宽（0 = 无）
    bool facade;                     // true = 封闭外壳打窗洞；false = 裸露骨架
    int  jag;                        // 顶部崩塌幅度
    int  holeN;                      // 爆破碎口数量
    int  holeX[MAX_HOLES], holeY[MAX_HOLES], holeZ[MAX_HOLES], holeR[MAX_HOLES];
    uint32_t tag;                    // 该塔的随机盐
};

struct Box {
    int x0, x1, y0, y1, z0, z1;
    bool hollow;                     // true = 只有外壁（悬空连廊 / 天桥）
};

static inline int floorDiv(int a, int b) {
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}
static inline int imod(int a, int m) { int r = a % m; return r < 0 ? r + m : r; }

// 立面窗洞：蜂巢式窗格，整格可被炸穿
static bool facadeHole(const Tower& t, int x, int y, int z, int dx, int dz, int HX, int HZ) {
    bool xFace = (dx >= HX - WALL + 1);
    bool zFace = (dz >= HZ - WALL + 1);
    if (xFace && zFace) return false;            // 转角柱保持连续，像真正的巨构框架

    int u  = xFace ? (z - t.cz) : (x - t.cx);
    int uu = u + 8192, vv = y + 8192;
    int cellU = uu / 8, cellV = vv / 10;
    int cu = uu % 8, cv = vv % 10;
    uint32_t salt = t.tag ^ (xFace ? 0x1111u : 0x2222u);

    if (rand01_3(cellU, cellV, 0, salt) < 0.36f) return true;   // 整个窗格被炸穿
    return (cu < 3 && cv < 5);                                   // 常规窗洞
}

static bool solidInTower(const Tower& t, int x, int y, int z) {
    if (y < t.y0) return false;
    int dx = abs(x - t.cx), dz = abs(z - t.cz);
    if (dx > t.hxSeg[0] + 3 || dz > t.hzSeg[0] + 3) return false;

    // 定位所在退台段
    int seg = -1;
    for (int i = 0; i < t.segCount; i++) {
        int a = (i == 0) ? t.y0 : t.top[i - 1];
        int b = t.top[i];
        if (y >= a && y < b) { seg = i; break; }
    }
    if (seg < 0) return false;

    const int HX = t.hxSeg[seg], HZ = t.hzSeg[seg];
    if (dx > HX + 3 || dz > HZ + 3) return false;

    // 顶部崩塌：只在最高一段生效，低频+高频叠出锯齿
    if (seg == t.segCount - 1 && t.jag > 0) {
        float n1 = rand01_3(x >> 3, 21, z >> 3, t.tag);
        float n2 = rand01_3(x, 23, z, t.tag);
        int cut = (int)((n1 * 0.72f + n2 * 0.28f) * (float)t.jag);
        if (y >= t.top[seg] - cut) return false;
    }
    // 底部撕裂：最下一段的下缘也是烂的，看得出是“悬在半空”
    if (seg == 0 && t.jag > 0) {
        float b1 = rand01_3(x >> 3, 41, z >> 3, t.tag);
        float b2 = rand01_3(x, 43, z, t.tag);
        int cut = (int)((b1 * 0.72f + b2 * 0.28f) * (float)(t.jag / 2));
        if (y < t.y0 + cut) return false;
    }

    bool inside = (dx <= HX && dz <= HZ);
    bool solid  = false;

    if (inside) {
        int rel = y - t.y0;
        bool slab = (imod(rel, FLOOR_STEP) < 2);                       // 巨型楼板
        bool core = (t.coreHalf > 0 && dx <= t.coreHalf && dz <= t.coreHalf);
        bool ring = (dx >= HX - WALL + 1) || (dz >= HZ - WALL + 1);    // 外壳

        if (t.facade) {
            if (ring && facadeHole(t, x, y, z, dx, dz, HX, HZ)) ring = false;
            solid = ring || slab || core;
        } else {
            // 裸露骨架：全平面柱网 + 楼板 + 核心筒 + 残存幕墙片段
            bool ribLine = (imod(dx, 10) < 2 || imod(dz, 10) < 2);
            bool remnant = ring && (rand01_3(x >> 3, 31, z >> 2, t.tag) < 0.20f);
            solid = ribLine || slab || core || remnant;
        }
    } else {
        // 外挂结构：竖向肋柱 + 水平腰箍（伸出立面 3 格）
        bool rib  = (imod(dx, 16) < 2 || imod(dz, 16) < 2);
        bool belt = (imod(y - t.y0, 20) < 2);
        solid = rib || belt;
    }

    if (!solid) return false;

    // 球形爆破碎口
    for (int i = 0; i < t.holeN; i++) {
        int ex = x - t.holeX[i], ey = y - t.holeY[i], ez = z - t.holeZ[i];
        int r = t.holeR[i];
        if (ex * ex + ey * ey + ez * ez < r * r) return false;
    }
    return true;
}

// 街区单元格 → 巨构参数（同一格永远得到同一结果）
static bool towerForCell(int gx, int gz, Tower& t) {
    const uint64_t s = G::seed
        ^ ((uint64_t)(uint32_t)gx * 0x9E3779B97F4A7C15ULL)
        ^ ((uint64_t)(uint32_t)gz * 0xC2B2AE3D27D4EB4FULL);
    Rng rng(s ^ 0x5EC7B911ULL);

    t.cx  = gx * CELL_PITCH + CELL_PITCH / 2 + rng.range(-10, 10);
    t.cz  = gz * CELL_PITCH + CELL_PITCH / 2 + rng.range(-10, 10);
    t.tag = (uint32_t)(s >> 32) ^ (uint32_t)s;

    if (rng.f01() < 0.16f) return false;          // 被完全夷平的街区

    t.y0 = BASE_Y + rng.range(0, 170);   // 每座巨构悬在不同高度，下缘参差
    // 街区尺度：近乎填满街区的巨构板楼，只在相邻体块之间留下窄缝峡谷
    int spanA = rng.range(30, 52);
    int spanB = max(18, spanA - rng.range(0, 24));
    if (rng.f01() < 0.5f) { t.hxSeg[0] = spanA; t.hzSeg[0] = spanB; }
    else                  { t.hxSeg[0] = spanB; t.hzSeg[0] = spanA; }

    // 避让出生点广场
    int ox = max(0, abs(t.cx) - t.hxSeg[0]);
    int oz = max(0, abs(t.cz) - t.hzSeg[0]);
    if (ox * ox + oz * oz < (ORIGIN_R + 4) * (ORIGIN_R + 4)) return false;

    t.facade   = rng.f01() > 0.34f;               // 约 2/3 封闭外壳，其余裸露骨架
    t.segCount = rng.range(1, 3);
    t.coreHalf = (rng.f01() < 0.72f) ? rng.range(3, 7) : 0;
    t.jag      = rng.range(8, 30) + (t.facade ? 0 : 12);

    int y  = t.y0;
    int hx = t.hxSeg[0], hz = t.hzSeg[0];
    for (int i = 0; i < t.segCount; i++) {
        t.hxSeg[i] = hx;
        t.hzSeg[i] = hz;
        int segH = (i == 0) ? rng.range(90, 200) : rng.range(45, 115);
        y = min(y + segH, RY1 - 26);
        t.top[i] = y;
        hx = max(12, (int)(hx * (0.58f + rng.f01() * 0.22f)));
        hz = max(12, (int)(hz * (0.58f + rng.f01() * 0.22f)));
    }
    for (int i = t.segCount; i < 3; i++) {
        t.top[i]  = t.top[t.segCount - 1];
        t.hxSeg[i] = t.hxSeg[t.segCount - 1];
        t.hzSeg[i] = t.hzSeg[t.segCount - 1];
    }

    // 爆破碎口
    t.holeN = rng.range(2, MAX_HOLES);
    for (int i = 0; i < t.holeN; i++) {
        int si = rng.range(0, t.segCount - 1);
        int yA = (si == 0) ? t.y0 : t.top[si - 1];
        int yB = t.top[si];
        int HX = t.hxSeg[si], HZ = t.hzSeg[si];
        t.holeX[i] = t.cx + rng.range(-HX, HX);
        t.holeZ[i] = t.cz + rng.range(-HZ, HZ);
        t.holeY[i] = rng.range(yA + 6, max(yA + 7, yB - 6));
        t.holeR[i] = rng.range(7, 15);
    }
    return true;
}

static void extentAt(const Tower& t, int y, int& hx, int& hz) {
    int seg = 0;
    for (int i = 0; i < t.segCount; i++) {
        int s0 = (i == 0) ? t.y0 : t.top[i - 1];
        if (y >= s0 && y < t.top[i]) { seg = i; break; }
    }
    hx = t.hxSeg[seg];
    hz = t.hzSeg[seg];
}

static inline bool boxContains(const Box& b, int x, int y, int z) {
    if (x < b.x0 || x > b.x1 || y < b.y0 || y > b.y1 || z < b.z0 || z > b.z1) return false;
    if (!b.hollow) return true;
    bool inner = (x > b.x0 && x < b.x1) && (y > b.y0 && y < b.y1) && (z > b.z0 && z < b.z1);
    return !inner;                                   // 只留外壁，中空成悬空连廊
}

static void pushSpan(vector<Box>& out, int p0, int p1, int q0, int q1, int y0, int y1,
                     bool alongX, bool hollow = true) {
    if (p1 < p0 || q1 < q0) return;
    if (alongX) out.push_back({p0, p1, y0, y1, q0, q1, hollow});
    else        out.push_back({q0, q1, y0, y1, p0, p1, hollow});
}

// 断头天桥：从立面甩出去、末端断裂的悬空走道
static void addStubs(const Tower& t, vector<Box>& out) {
    Rng rng(((uint64_t)t.tag << 1) ^ 0x5717B0ULL);
    int n = rng.range(0, 3);
    for (int i = 0; i < n; i++) {
        int dir  = rng.range(0, 3);
        int yB   = rng.range(t.y0 + 40, max(t.y0 + 41, t.top[0] - 16));
        int len  = rng.range(12, 40);
        const int half = 2;
        int hx = t.hxSeg[0], hz = t.hzSeg[0];
        int y0 = yB - half, y1 = yB + half;
        switch (dir) {
        case 0:  pushSpan(out, t.cx + hx - 1, t.cx + hx + len, t.cz - half, t.cz + half, y0, y1, true);  break;
        case 1:  pushSpan(out, t.cx - hx - len, t.cx - hx + 1, t.cz - half, t.cz + half, y0, y1, true);  break;
        case 2:  pushSpan(out, t.cz + hz - 1, t.cz + hz + len, t.cx - half, t.cx + half, y0, y1, false); break;
        default: pushSpan(out, t.cz - hz - len, t.cz - hz + 1, t.cx - half, t.cx + half, y0, y1, false); break;
        }
    }
}

// 悬空连廊：连接两座相邻巨构，中段大概率断裂
static void addBridge(const Tower& a, const Tower& b, bool alongX, vector<Box>& out) {
    int aTop = min(a.top[0], a.top[a.segCount - 1]);
    int bTop = min(b.top[0], b.top[b.segCount - 1]);
    int lo = max(a.y0, b.y0) + 30;
    int hi = min(aTop, bTop) - 20;
    if (hi <= lo) return;

    Rng rng(((uint64_t)a.tag << 32) ^ (uint64_t)b.tag ^ 0xB41D6E01ULL);
    int yB = rng.range(lo, hi);

    int ahx, ahz, bhx, bhz;
    extentAt(a, yB, ahx, ahz);
    extentAt(b, yB, bhx, bhz);

    // 统一到“沿轴 P / 横轴 Q”坐标
    const Tower* L = &a; const Tower* R = &b;
    int lP, lQ, rP, rQ;
    if (alongX) { lP = ahx; lQ = ahz; rP = bhx; rQ = bhz; }
    else        { lP = ahz; lQ = ahx; rP = bhz; rQ = bhx; }

    int aP = alongX ? a.cx : a.cz, aQ = alongX ? a.cz : a.cx;
    int bP = alongX ? b.cx : b.cz, bQ = alongX ? b.cz : b.cx;
    if (aP > bP) {
        L = &b; R = &a;
        int tp = lP, tq = lQ; lP = rP; lQ = rQ; rP = tp; rQ = tq;
        int tP = aP, tQ = aQ; aP = bP; aQ = bQ; bP = tP; bQ = tQ;
    }
    (void)L; (void)R;

    const int halfW = 2, halfH = 2;
    int qlo = max(aQ - lQ, bQ - rQ) + halfW + 1;
    int qhi = min(aQ + lQ, bQ + rQ) - halfW - 1;
    if (qhi < qlo) return;
    int qc = (qlo + qhi) / 2;

    int p0 = aP + lP - 1;
    int p1 = bP - rP + 1;
    if (p1 - p0 < 10) return;

    int y0 = yB - halfH, y1 = yB + halfH;
    if (rng.f01() < 0.55f) {
        int len = p1 - p0 + 1;
        int gap = min(len - 4, rng.range(6, 16));
        if (gap < 2) gap = 2;
        int g0 = p0 + (len - gap) / 2;
        pushSpan(out, p0, g0 - 1, qc - halfW, qc + halfW, y0, y1, alongX);
        pushSpan(out, g0 + gap, p1, qc - halfW, qc + halfW, y0, y1, alongX);
    } else {
        pushSpan(out, p0, p1, qc - halfW, qc + halfW, y0, y1, alongX);
    }
}

// 悬空碎块：被掀起来的巨构残片，给虚空一个尺度参照
static void addDebris(int gx, int gz, vector<Box>& out) {
    uint64_t s = G::seed
        ^ ((uint64_t)(uint32_t)gx * 0x94D049BB133111EBULL)
        ^ ((uint64_t)(uint32_t)gz * 0xD6E8FEB86659FD93ULL);
    Rng rng(s ^ 0xDEB71AULL);
    int n = rng.range(0, 3);
    for (int i = 0; i < n; i++) {
        int hx = rng.range(4, 13), hz = rng.range(4, 13);
        int ox = rng.range(0, CELL_PITCH);
        int oz = rng.range(0, CELL_PITCH);
        int y  = rng.range(BASE_Y + 30, RY1 - 130);
        int th = rng.range(2, 5);
        out.push_back({gx * CELL_PITCH + ox - hx, gx * CELL_PITCH + ox + hx,
                       y, y + th,
                       gz * CELL_PITCH + oz - hz, gz * CELL_PITCH + oz + hz, false});
    }
}

static void fillChunk(G::ChunkData& cd, int cx, int cz) {
    static bool logged = false;
    if (!logged) { printf("[MOD] Cyber Ruin Megastructure enabled (STONE only)\n"); logged = true; }

    const int px = cx * CHUNK_SIZE;
    const int pz = cz * CHUNK_SIZE;

    static thread_local vector<Tower> towers;
    static thread_local vector<Box>   boxes;
    towers.clear();
    boxes.clear();

    const int MARGIN = 96;   // 一座巨构 + 断头天桥的最大外延
    int gx0 = floorDiv(px - MARGIN, CELL_PITCH), gx1 = floorDiv(px + CHUNK_SIZE + MARGIN, CELL_PITCH);
    int gz0 = floorDiv(pz - MARGIN, CELL_PITCH), gz1 = floorDiv(pz + CHUNK_SIZE + MARGIN, CELL_PITCH);

    for (int gz = gz0; gz <= gz1; gz++)
    for (int gx = gx0; gx <= gx1; gx++) {
        Tower t;
        if (towerForCell(gx, gz, t)) {
            // 只保留真正压到本区块的巨构，逐格测试的候选数就降到个位数
            if (t.cx + t.hxSeg[0] + 4 >= px && t.cx - t.hxSeg[0] - 4 <= px + CHUNK_SIZE &&
                t.cz + t.hzSeg[0] + 4 >= pz && t.cz - t.hzSeg[0] - 4 <= pz + CHUNK_SIZE)
                towers.push_back(t);
            addStubs(t, boxes);
        }
        addDebris(gx, gz, boxes);        // 悬空碎块，和有没有塔无关
    }

    // 天桥：连接相邻街区已成形的巨构残骸
    for (int gz = gz0; gz <= gz1; gz++)
    for (int gx = gx0; gx <= gx1; gx++) {
        Tower a, b;
        if (!towerForCell(gx, gz, a)) continue;
        if (towerForCell(gx + 1, gz, b)) addBridge(a, b, true,  boxes);
        if (towerForCell(gx, gz + 1, b)) addBridge(a, b, false, boxes);
    }

    // 同样只留下压到本区块的悬空构件
    boxes.erase(remove_if(boxes.begin(), boxes.end(), [&](const Box& b) {
        return b.x1 < px || b.x0 >= px + CHUNK_SIZE ||
               b.z1 < pz || b.z0 >= pz + CHUNK_SIZE;
    }), boxes.end());

    // 每列最高点，避免整列从 RY0 扫到 RY1
    int colTop[CHUNK_SIZE][CHUNK_SIZE];
    for (int lz = 0; lz < CHUNK_SIZE; lz++)
    for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        int wx = px + lx, wz = pz + lz;
        int top = BASE_Y;                // 没有地面，从巨构底部起算
        for (const Tower& t : towers) {
            int dx = abs(wx - t.cx), dz = abs(wz - t.cz);
            if (dx <= t.hxSeg[0] + 3 && dz <= t.hzSeg[0] + 3)
                top = max(top, t.top[t.segCount - 1]);
        }
        for (const Box& b : boxes)
            if (wx >= b.x0 && wx <= b.x1 && wz >= b.z0 && wz <= b.z1)
                top = max(top, b.y1);
        colTop[lz][lx] = min(top, RY1 - 1);
    }

    for (int lz = 0; lz < CHUNK_SIZE; lz++)
    for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        int wx = px + lx, wz = pz + lz;
        cd.biomes[chunkBiomeIndex(lx, lz)] = (uint8_t)Biome::PLAINS;

        // ★ 不铺任何地面：巨构整块悬在虚空里
        int yTop = colTop[lz][lx];
        for (int y = BASE_Y; y <= yTop; y++) {
            bool solid = false;
            for (const Tower& t : towers) {
                if (solidInTower(t, wx, y, wz)) { solid = true; break; }
            }
            if (!solid) {
                for (const Box& b : boxes) {
                    if (boxContains(b, wx, y, wz)) { solid = true; break; }
                }
            }
            if (solid) cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)Block::STONE;
        }
    }

    CalculateLightBFS(cd, cx, cz);
}

} // namespace CyberRuin

static void generateChunkData(G::ChunkData& cd, int cx, int cz)
{
    // ★ 赛博废墟巨构拦截（优先级高于矩阵模式）
    if (g_modSettings.loaded && g_modSettings.cyberRuinMode)
    {
        CyberRuin::fillChunk(cd, cx, cz);   // 内部已调 CalculateLightBFS
        return;
    }

    // ★ 矩阵模式拦截（原样保留）
    if (g_modSettings.loaded && g_modSettings.gridMode)
    {
        for (int lx = 0; lx < CHUNK_SIZE; lx++) {
            for (int lz = 0; lz < CHUNK_SIZE; lz++) {
                int wx = cx * CHUNK_SIZE + lx;
                int wz = cz * CHUNK_SIZE + lz;
                cd.biomes[chunkBiomeIndex(lx, lz)] = (uint8_t)Biome::PLAINS;
                for (int y = RY0; y < RY1; y++) {
                    if (wx % 8 == 0 && y % 8 == 0 && wz % 8 == 0)
                        cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)Block::STONE;
                    else
                        cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)Block::AIR;
                }
            }
        }
        for (int lx = 0; lx < CHUNK_SIZE; lx++) {
            for (int lz = 0; lz < CHUNK_SIZE; lz++) {
                int skyLight = 15;
                for (int y = RY1 - 1; y >= RY0; y--) {
                    Block b = (Block)cd.blocks[chunkBlockIndex(lx, y, lz)];
                    if (!isTransparent(b) && b != Block::GLASS) skyLight = 0;
                    else if (b == Block::WATER) skyLight = max(0, skyLight - 2);
                    cd.lightMap[chunkBlockIndex(lx, y, lz)] = (uint8_t)skyLight;
                }
            }
        }
        return;
    }

    // ============================================================
    // Pass 1: 每列采样 5 参数 → 群系 → 目标高度（不再做 9x9 平滑）
    // ============================================================
    // ============================================================
    // 高度图（原版）：24×24 采样 + 9×9×4 轮平滑
    // ============================================================
    const int CHUNK_EXT = 4;
    const int HW = CHUNK_SIZE + 2 * CHUNK_EXT;
    static thread_local vector<float> heights;
    heights.assign(HW * HW, 0.0f);
    computeChunkHeight(cx, cz, heights.data());

    float centerH[CHUNK_SIZE][CHUNK_SIZE];
    for (int lz = 0; lz < CHUNK_SIZE; lz++)
        for (int lx = 0; lx < CHUNK_SIZE; lx++)
            centerH[lz][lx] = heights[(lz + CHUNK_EXT) * HW + (lx + CHUNK_EXT)];

    // 群系采样
    for (int lz = 0; lz < CHUNK_SIZE; lz++) for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        int wx = cx * CHUNK_SIZE + lx;
        int wz = cz * CHUNK_SIZE + lz;
        float wxF = (float)wx, wzF = (float)wz;
        G::nWeird.domainWarp(wxF, wzF, 20.0f);
        Climate c;
        c.temperature     = widen01(G::nTemp.fbm(wxF*0.0050f, wzF*0.0050f, 4), 2.8f);
        c.humidity        = widen01(G::nHum.fbm(wxF*0.0060f + 100.0f, wzF*0.0060f + 50.0f, 4), 2.8f);
        c.continentalness = widen01(G::nCont.fbm(wxF*0.0060f + 200.0f, wzF*0.0060f + 150.0f, 4), 2.8f);
        c.erosion         = widen01(G::nEro.fbm(wxF*0.0080f, wzF*0.0080f, 3), 2.8f);
        c.weirdness       = widen01(G::nWeird.fbm(wxF*0.0100f, wzF*0.0100f, 2), 2.5f);
        cd.biomes[chunkBiomeIndex(lx, lz)] = (uint8_t)selectBiome(c);
    }

    // ============================================================
    // 按列填充（原版）：实体 + 涂装 + 填水 + 冰 + 水下顶面
    // ============================================================
    for (int lz = 0; lz < CHUNK_SIZE; lz++) for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        int wx = cx * CHUNK_SIZE + lx;
        int wz = cz * CHUNK_SIZE + lz;
        Biome b = (Biome)cd.biomes[chunkBiomeIndex(lx, lz)];
        BiomeProfile p = biomeProfile(b);

        int surface = (int)centerH[lz][lx];
        if (b == Biome::RIVER || b == Biome::FROZEN_RIVER) surface -= 4;
        if (g_modSettings.loaded && g_modSettings.noHeightLimit) {
            surface = max(RY0 + 5, surface);
            if (surface >= RY1 - 1) surface = RY1 - 2;
        } else {
            surface = max(RY0 + 5, min(RY1 - 8, surface));
        }

        for (int y = RY0; y <= surface; y++) {
            Block blk;
            if (y < -56) blk = Block::DEEPSLATE;
            else if (y < 8) blk = (rand01_3(wx,y,wz, seed32(0xAB)) < 0.15f) ? Block::TUFF : Block::DEEPSLATE;
            else blk = Block::STONE;
            if (y == surface) {
                blk = p.surface;
                if (p.snowy && y >= 68) blk = Block::SNOW_BLOCK;
            } else if (y > surface - 4) blk = p.subsurface;
            if (b == Biome::DESERT && y > surface - 6 && y < surface) blk = Block::SANDSTONE;
            if ((b == Biome::BADLANDS || b == Biome::ERODED_BADLANDS || b == Biome::WOODED_BADLANDS)
                && y > surface - 8 && y < surface)
                blk = (rand01_3(wx,y,wz, seed32(0xCD)) < 0.5f) ? Block::RED_SANDSTONE : Block::TERRACOTTA;
            cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)blk;
        }
        for (int y = surface + 1; y <= SEA_LEVEL; y++)
            if (cd.blocks[chunkBlockIndex(lx, y, lz)] == (uint8_t)Block::AIR)
                cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)Block::WATER;
        if (p.snowy && cd.blocks[chunkBlockIndex(lx, SEA_LEVEL, lz)] == (uint8_t)Block::WATER)
            cd.blocks[chunkBlockIndex(lx, SEA_LEVEL, lz)] = (uint8_t)Block::ICE;
        if (p.ocean && surface < SEA_LEVEL)
            cd.blocks[chunkBlockIndex(lx, surface, lz)] = (uint8_t)p.underwater;
    }

    // ============================================================
    // 峡谷后挖（原版行为：地表裂缝）
    // ============================================================
    for (int lz = 0; lz < CHUNK_SIZE; lz++) for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        int wx = cx * CHUNK_SIZE + lx;
        int wz = cz * CHUNK_SIZE + lz;
        for (int y = RY1 - 1; y >= RY0 + 1; y--) {
            uint8_t vb = cd.blocks[chunkBlockIndex(lx, y, lz)];
            Block b = (Block)vb;
            if (b == Block::AIR || b == Block::WATER || b == Block::LAVA) continue;
            if (inCanyon(wx, y, wz)) cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)Block::AIR;
        }
    }

    // ============================================================
    // 洞穴（“好点了”整合版：疏密掩码 + 意面下限）
    // ============================================================
    {
        const Tuning& t = g_tuning;
        float cFreq  = t.cheeseFreq;
        float cVFreq = t.cheeseFreq * 1.5f;
        const float spagFreqXZ   = 0.012f;
        const float spagFreqY    = 0.018f;
        const float noodleFreqXZ = 0.024f;
        const float noodleFreqY  = 0.034f;

        for (int lz = 0; lz < CHUNK_SIZE; lz++)
        for (int lx = 0; lx < CHUNK_SIZE; lx++)
        {
            int wx = cx * CHUNK_SIZE + lx;
            int wz = cz * CHUNK_SIZE + lz;
            float wxF = (float)wx, wzF = (float)wz;
            int surfaceY = (int)centerH[lz][lx];

            int caveCeil = surfaceY - 6;
            if (caveCeil > 110) caveCeil = 110;
            if (caveCeil < RY0 + 4) caveCeil = RY0 + 3;

            int yTop = caveCeil, yBot = RY0 + 3;
            int ySpan = max(1, yTop - yBot);

            float caveMask = G::nDetail.sample(wxF * 0.004f, wzF * 0.004f);
            float densityMul = 0.50f + 1.00f * caveMask;

            for (int y = yBot; y <= yTop; y++)
            {
                Block b = (Block)cd.blocks[chunkBlockIndex(lx, y, lz)];
                if (b == Block::AIR || b == Block::WATER || b == Block::LAVA) continue;

                float depthFrac = (float)(yTop - y) / (float)ySpan;
                depthFrac = max(0.0f, min(1.0f, depthFrac));
                float yF = (float)y;

                bool cave = false;

                if (depthFrac > 0.25f)
                {
                    float c1 = G::nCheese .fbm(wxF * cFreq, yF * cVFreq, wzF * cFreq, 2) - 0.5f;
                    float c2 = G::nCheese2.fbm(wxF * cFreq, yF * cVFreq, wzF * cFreq, 2) - 0.5f;
                    float t0 = (depthFrac - 0.25f) / 0.75f;
                    float th = (0.00065f + 0.00090f * t0) * 1.3f * densityMul;
                    if (y < -48) th *= 0.5f;
                    if (c1*c1 + c2*c2 < th) cave = true;
                }

                if (!cave)
                {
                    float th = max(0.00014f, (0.00018f + 0.00022f * depthFrac) * densityMul);
                    float s1 = G::nSpag .fbm(wxF * spagFreqXZ, yF * spagFreqY, wzF * spagFreqXZ, 2) - 0.5f;
                    float s2 = G::nSpag2.fbm(wxF * spagFreqXZ, yF * spagFreqY, wzF * spagFreqXZ, 2) - 0.5f;
                    if (s1*s1 + s2*s2 < th) cave = true;
                }

                if (!cave)
                {
                    float th = max(0.00009f, (0.00012f + 0.00020f * depthFrac) * densityMul);
                    float n1 = G::nNoodle .fbm(wxF * noodleFreqXZ, yF * noodleFreqY, wzF * noodleFreqXZ, 2) - 0.5f;
                    float n2 = G::nNoodle2.fbm(wxF * noodleFreqXZ, yF * noodleFreqY, wzF * noodleFreqXZ, 2) - 0.5f;
                    if (n1*n1 + n2*n2 < th) cave = true;
                }

                if (cave) cd.blocks[chunkBlockIndex(lx, y, lz)] = (uint8_t)Block::AIR;
            }
        }
    }


    // ===== 岩石变种斑块（原样保留）=====
    {
        Rng rng(chunkRngSeed(cx, cz) ^ 0x1234567890ULL);
        for (int k = 0; k < 4; k++) {
            int px = rng.range(0, 15), pz = rng.range(0, 15);
            int py = rng.range(RY0 + 5, 50), r = rng.range(3, 7);
            Block variant = (Block)rng.range((int)Block::ANDESITE, (int)Block::GRANITE);
            for (int dx = -r; dx <= r; dx++)
            for (int dy = -r; dy <= r; dy++)
            for (int dz = -r; dz <= r; dz++) {
                if (dx*dx + dy*dy + dz*dz > r*r) continue;
                int qx = px+dx, qz = pz+dz;
                if (qx < 0 || qx >= CHUNK_SIZE || qz < 0 || qz >= CHUNK_SIZE) continue;
                int qy = py+dy;
                if (qy < RY0 || qy >= RY1) continue;
                Block bb = (Block)cd.blocks[chunkBlockIndex(qx, qy, qz)];
                if (bb == Block::STONE || bb == Block::DEEPSLATE)
                    cd.blocks[chunkBlockIndex(qx, qy, qz)] = (uint8_t)variant;
            }
        }
    }

    // ===== 矿洞 tubes（原样 + 一行地表保护）=====
    {
        int wx0 = cx * CHUNK_SIZE, wz0 = cz * CHUNK_SIZE;
        float fwx0 = (float)wx0, fwx1 = (float)(wx0 + CHUNK_SIZE);
        float fwz0 = (float)wz0, fwz1 = (float)(wz0 + CHUNK_SIZE);
        const float yLo = (float)(RY0 + 3), yHi = 52.0f;
        for (auto& tb : g_tubes) {
            if (tb.maxX < fwx0 || tb.minX >= fwx1) continue;
            if (tb.maxZ < fwz0 || tb.minZ >= fwz1) continue;
            if (tb.maxY < yLo || tb.minY > yHi) continue;
            int NP = (int)tb.points.size();
            for (int s = 0; s < NP; s++) {
                float px = tb.points[s].x, py = tb.points[s].y, pz = tb.points[s].z;
                int r = (int)tb.radii[s];
                int gx = (int)floorf(px), gy = (int)floorf(py), gz = (int)floorf(pz);
                if (gx + r < wx0 || gx - r >= wx0 + CHUNK_SIZE) continue;
                if (gz + r < wz0 || gz - r >= wz0 + CHUNK_SIZE) continue;
                if (gy + r < (int)yLo || gy - r > (int)yHi) continue;
                for (int ox = -r; ox <= r; ox++)
                for (int oy = -r; oy <= r; oy++)
                for (int oz = -r; oz <= r; oz++) {
                    if (ox*ox + oy*oy + oz*oz > r*r) continue;
                    int qx = gx + ox, qy = gy + oy, qz = gz + oz;
                    if (qx < wx0 || qx >= wx0+CHUNK_SIZE || qz < wz0 || qz >= wz0+CHUNK_SIZE) continue;
                    if (qy < RY0 + 3 || qy > 52) continue;
                    int lx = qx - wx0, lz2 = qz - wz0;
                    if (qy >= (int)centerH[lz2][lx] - 5) continue; // ★ 距地表<5 不刻（水边防撕裂）
                    size_t idx = chunkBlockIndex(lx, qy, lz2);
                    Block bb = (Block)cd.blocks[idx];
                    if (bb != Block::AIR && bb != Block::WATER && bb != Block::LAVA)
                        cd.blocks[idx] = (uint8_t)Block::AIR;
                }
            }
        }
    }



    for (int lz = 0; lz < CHUNK_SIZE; lz++) for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        int wx = cx * CHUNK_SIZE + lx;
        int wz = cz * CHUNK_SIZE + lz;
        float wLevel = G::nAquifer.fbm(wx*0.008f, 0.5f, wz*0.008f, 3) * 20.0f + 15.0f;
        int yMax = min(30, (int)wLevel);
        for (int y = RY0 + 1; y <= yMax; y++) {
            if (y < 0) continue;
            size_t idx = chunkBlockIndex(lx, y, lz);
            if (cd.blocks[idx] != (uint8_t)Block::AIR) continue;
            if (inCanyon(wx, y, wz)) continue;
            float p = (wLevel - y) / wLevel;
            p = min(0.4f, p);
            if (rand01_3(wx, y, wz, seed32(0xA1B2)) < p * 0.08f)
                cd.blocks[idx] = (uint8_t)Block::WATER;
        }
        for (int y = RY0 + 1; y < 0; y++) {
            size_t idx = chunkBlockIndex(lx, y, lz);
            if (cd.blocks[idx] != (uint8_t)Block::AIR) continue;
            float l = G::nLava.fbm(wx*0.03f, y*0.03f, wz*0.03f, 2);
            if (y < -54 || (y < -30 && l > 0.65f))
                cd.blocks[idx] = (uint8_t)Block::LAVA;
        }
    }

    for (int lz = 0; lz < CHUNK_SIZE; lz++) for (int lx = 0; lx < CHUNK_SIZE; lx++) {
        for (int y = RY1 - 2; y >= RY0; y--) {
            size_t idx = chunkBlockIndex(lx, y, lz);
            if (cd.blocks[idx] != (uint8_t)Block::AIR) continue;
            if (y > SEA_LEVEL) continue;
            Block above = (Block)cd.blocks[chunkBlockIndex(lx, y + 1, lz)];
            if (above == Block::WATER) {
                cd.blocks[idx] = (uint8_t)Block::WATER;
            }
        }
    }

    {
        Rng rng(chunkRngSeed(cx, cz) ^ 0x55AA55AAULL);
        struct OreSpec { Block ore; int minY, maxY, veins, size; };
        static const OreSpec specs[] = {
            { Block::COAL_ORE,      5, 200, 20, 17 },
            { Block::IRON_ORE,    -24,  56, 12,  9 },
            { Block::COPPER_ORE,  -16, 112, 10,  9 },
            { Block::GOLD_ORE,    -60,  32,  4,  6 },
            { Block::REDSTONE_ORE,-60,  15,  5,  8 },
            { Block::LAPIS_ORE,   -60,  30,  3,  7 },
            { Block::DIAMOND_ORE, -60,  16,  2,  5 },
            { Block::EMERALD_ORE, -16, 196,  1,  4 },
        };
        for (auto& s : specs) {
            for (int i = 0; i < s.veins; i++) {
                int x = rng.range(2, 13), z = rng.range(2, 13);
                int y = rng.range(s.minY, s.maxY);
                int size = rng.range(3, s.size);
                for (int k = 0; k < size; k++) {
                    if (x >= 0 && x < CHUNK_SIZE && z >= 0 && z < CHUNK_SIZE
                        && y >= RY0 && y < RY1) {
                        size_t idx = chunkBlockIndex(x, y, z);
                        Block b = (Block)cd.blocks[idx];
                        if (b == Block::STONE || b == Block::DEEPSLATE ||
                            b == Block::ANDESITE || b == Block::DIORITE ||
                            b == Block::GRANITE || b == Block::TUFF)
                            cd.blocks[idx] = (uint8_t)s.ore;
                    }
                    int d = rng.range(0, 5);
                    if (d == 0) x++; else if (d == 1) x--;
                    else if (d == 2) y++; else if (d == 3) y--;
                    else if (d == 4) z++; else z--;
                }
            }
        }
    }

    {
        Rng rng(chunkRngSeed(cx, cz) ^ 0xAA55AA55ULL);
        for (int lx = 2; lx < CHUNK_SIZE - 2; lx++) for (int lz = 2; lz < CHUNK_SIZE - 2; lz++) {
            if (rng.f01() > 0.012f) continue;
            int wx = cx * CHUNK_SIZE + lx, wz = cz * CHUNK_SIZE + lz;
            Biome b = (Biome)cd.biomes[chunkBiomeIndex(lx, lz)];
            BiomeProfile p = biomeProfile(b);
            if (p.ocean || b == Biome::RIVER || b == Biome::FROZEN_RIVER) continue;

            int surface = -1;
            for (int y = RY1 - 2; y > RY0; y--) {
                Block blk = (Block)cd.blocks[chunkBlockIndex(lx, y, lz)];
                if (blk == Block::GRASS || blk == Block::SAND || blk == Block::SNOW_BLOCK
                    || blk == Block::PODZOL || blk == Block::MYCELIUM || blk == Block::RED_SAND) {
                    surface = y; break;
                }
            }
            if (surface < 0 || surface < SEA_LEVEL) continue;
            if (inCanyon(wx, surface + 1, wz)) continue;

            Block logBlk = Block::OAK_LOG, leafBlk = Block::OAK_LEAVES;
            if (b == Biome::TAIGA || b == Biome::SNOWY_TAIGA || b == Biome::OLD_GROWTH_TAIGA) {
                logBlk = Block::SPRUCE_LOG; leafBlk = Block::SPRUCE_LEAVES;
            } else if (b == Biome::BIRCH_FOREST) {
                logBlk = Block::BIRCH_LOG; leafBlk = Block::BIRCH_LEAVES;
            } else if (b == Biome::JUNGLE || b == Biome::SPARSE_JUNGLE || b == Biome::BAMBOO_JUNGLE) {
                logBlk = Block::JUNGLE_LOG; leafBlk = Block::JUNGLE_LEAVES;
            } else if (b == Biome::DARK_FOREST) {
                logBlk = Block::DARK_OAK_LOG; leafBlk = Block::DARK_OAK_LEAVES;
            } else if (b == Biome::SAVANNA || b == Biome::SAVANNA_PLATEAU || b == Biome::WINDSWEPT_SAVANNA) {
                logBlk = Block::ACACIA_LOG; leafBlk = Block::ACACIA_LEAVES;
            }

            int h = rng.range(4, 7);
            if (surface + h + 3 >= RY1) continue;
            for (int i = 0; i < h; i++) {
                if (surface + 1 + i < RY1)
                    cd.blocks[chunkBlockIndex(lx, surface + 1 + i, lz)] = (uint8_t)logBlk;
            }
            int top = surface + h;
            int rr = (b == Biome::JUNGLE || b == Biome::DARK_FOREST) ? 3 : 2;
            for (int dx = -rr; dx <= rr; dx++) for (int dz = -rr; dz <= rr; dz++) for (int dy = -2; dy <= 1; dy++) {
                if (dx*dx + dz*dz + dy*dy > rr*rr + 1) continue;
                int qx = lx+dx, qz = lz+dz;
                if (qx < 0 || qx >= CHUNK_SIZE || qz < 0 || qz >= CHUNK_SIZE) continue;
                int qy = top + dy;
                if (qy < RY0 || qy >= RY1) continue;
                size_t idx = chunkBlockIndex(qx, qy, qz);
                if (cd.blocks[idx] == (uint8_t)Block::AIR)
                    cd.blocks[idx] = (uint8_t)leafBlk;
            }
        }
    }
    // 生成完毕，执行 BFS 计算光照！
    CalculateLightBFS(cd, cx, cz);
}

// ============================================================
// Section 6.5. .map 存档系统
// ============================================================
namespace Save {

static const char     MAGIC[8]  = {'V','O','X','M','A','P','0','9'};
static const uint32_t VERSION   = 9;
static const uint32_t RECORD_TAG = 0xC4A40BEDu;

struct FileHeader {
    char     magic[8];
    uint32_t version;
    uint32_t _pad;
    uint64_t seed;
    Tuning   tuning;
    int32_t  spawnX, spawnY, spawnZ;
    int32_t  _pad2;
};

struct ChunkRecord {
    uint32_t tag;
    int32_t  cx;
    int32_t  cz;
    uint32_t byteCount;
};

class Store {
public:
    FILE*    fp = nullptr;
    wstring  path;
    unordered_map<uint64_t, uint64_t> chunkOffsets;
    mutex    ioMutex;

    bool open(const wstring& p, bool createIfMissing) {
        path = p;
        fp = _wfopen(p.c_str(), L"r+b");
        if (!fp && createIfMissing) {
            fp = _wfopen(p.c_str(), L"w+b");
            if (!fp) return false;
            writeHeader();
            return true;
        }
        if (!fp) return false;
        if (!readHeader()) {
            fclose(fp);
            fp = nullptr;
            return false;
        }
        scanIndex();
        return true;
    }

    void close() {
        if (fp) { fflush(fp); fclose(fp); fp = nullptr; }
    }

    ~Store() { close(); }

    bool writeChunk(int cx, int cz, const G::ChunkData& cd) {
        if (!fp) return false;
        lock_guard<mutex> lk(ioMutex);
        vector<uint8_t> buf(CHUNK_BLOCK_COUNT + CHUNK_BIOME_COUNT);
        memcpy(buf.data(), cd.blocks.data(), CHUNK_BLOCK_COUNT);
        memcpy(buf.data() + CHUNK_BLOCK_COUNT, cd.biomes.data(), CHUNK_BIOME_COUNT);

        uint64_t key = chunkKey(cx, cz);
        auto it = chunkOffsets.find(key);
        if (it != chunkOffsets.end()) {
            _fseeki64(fp, (long long)it->second, SEEK_SET);
            fwrite(buf.data(), 1, buf.size(), fp);
        } else {
            _fseeki64(fp, 0, SEEK_END);
            uint64_t off = (uint64_t)_ftelli64(fp);
            ChunkRecord rec;
            rec.tag = RECORD_TAG;
            rec.cx = cx;
            rec.cz = cz;
            rec.byteCount = (uint32_t)buf.size();
            fwrite(&rec, sizeof(rec), 1, fp);
            fwrite(buf.data(), 1, buf.size(), fp);
            chunkOffsets[key] = off + sizeof(rec);
        }
        fflush(fp);
        return true;
    }

    bool readChunk(int cx, int cz, G::ChunkData& cd) {
        if (!fp) return false;
        lock_guard<mutex> lk(ioMutex);
        uint64_t key = chunkKey(cx, cz);
        auto it = chunkOffsets.find(key);
        if (it == chunkOffsets.end()) return false;
        _fseeki64(fp, (long long)it->second, SEEK_SET);
        vector<uint8_t> buf(CHUNK_BLOCK_COUNT + CHUNK_BIOME_COUNT);
        size_t n = fread(buf.data(), 1, buf.size(), fp);
        if (n != buf.size()) return false;
        memcpy(cd.blocks.data(), buf.data(), CHUNK_BLOCK_COUNT);
        memcpy(cd.biomes.data(), buf.data() + CHUNK_BLOCK_COUNT, CHUNK_BIOME_COUNT);
        return true;
    }

    void flush() { if (fp) fflush(fp); }

private:
    bool writeHeader() {
        if (!fp) return false;
        FileHeader h = {};
        memcpy(h.magic, MAGIC, 8);
        h.version = VERSION;
        h.seed = G::seed;
        h.tuning = g_tuning;
        h.spawnX = (int32_t)G::camPos.x;
        h.spawnY = (int32_t)G::camPos.y;
        h.spawnZ = (int32_t)G::camPos.z;
        _fseeki64(fp, 0, SEEK_SET);
        fwrite(&h, sizeof(h), 1, fp);
        return true;
    }

    bool readHeader() {
        if (!fp) return false;
        _fseeki64(fp, 0, SEEK_SET);
        FileHeader h;
        if (fread(&h, sizeof(h), 1, fp) != 1) return false;
        if (memcmp(h.magic, MAGIC, 8) != 0) return false;
        if (h.version != VERSION) {
            printf("[SAVE] Version mismatch (%u vs %u)\n", h.version, VERSION);
            return false;
        }
        G::seed = h.seed;
        g_tuning = h.tuning;
        reseedAllNoise(G::seed);
        generateCanyons(G::seed);
        generateTubes(G::seed);
        G::camPos = XMFLOAT3((float)h.spawnX + 0.5f,
                              (float)h.spawnY,
                              (float)h.spawnZ + 0.5f);
        printf("[SAVE] Header OK seed=%llX spawn=(%d,%d,%d)\n",
               (unsigned long long)G::seed, h.spawnX, h.spawnY, h.spawnZ);
        return true;
    }

    void scanIndex() {
        chunkOffsets.clear();
        _fseeki64(fp, (long long)sizeof(FileHeader), SEEK_SET);
        ChunkRecord rec;
        while (fread(&rec, sizeof(rec), 1, fp) == 1) {
            if (rec.tag != RECORD_TAG) break;
            int64_t dataPos = _ftelli64(fp);
            chunkOffsets[chunkKey(rec.cx, rec.cz)] = (uint64_t)dataPos;
            _fseeki64(fp, (long long)rec.byteCount, SEEK_CUR);
        }
        printf("[SAVE] Indexed %zu chunks.\n", chunkOffsets.size());
    }
};

static Store g_store;

} // namespace Save

// ============================================================
// Section 7. 网格构建
// ============================================================
struct Vertex {
    XMFLOAT3 pos;
    XMFLOAT3 normal;
    XMFLOAT3 color;
    XMFLOAT2 uv;
    float    texLayer;
    float    shade;
    float    light; // ★ 新增：光照强度
};
struct MeshData {
    vector<Vertex>   vertices;
    vector<uint32_t> indices;
};

static const int FACE_DIRS[6][3] = {
    { 1, 0, 0}, {-1, 0, 0}, { 0, 1, 0}, { 0,-1, 0}, { 0, 0, 1}, { 0, 0,-1}
};
static const float FACE_VERTS[6][4][3] = {
    {{1,0,1},{1,0,0},{1,1,0},{1,1,1}},
    {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
    {{0,1,1},{1,1,1},{1,1,0},{0,1,0}},
    {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
    {{0,0,1},{1,0,1},{1,1,1},{0,1,1}},
    {{1,0,0},{0,0,0},{0,1,0},{1,1,0}}
};

static const float FACE_UVS[4][2] = {
    {0.0f, 1.0f},
    {1.0f, 1.0f},
    {1.0f, 0.0f},
    {0.0f, 0.0f},
};

struct ChunkCache {
    shared_ptr<G::ChunkData> data[3][3];
    int baseCx = 0, baseCz = 0;
    bool allLoaded = false;

    void load(int cx, int cz) {
        baseCx = cx - 1; baseCz = cz - 1;
        allLoaded = true;
        lock_guard<mutex> lk(G::chunksMutex);
        for (int dz = 0; dz < 3; dz++) for (int dx = 0; dx < 3; dx++) {
            auto it = G::chunks.find(chunkKey(cx + dx - 1, cz + dz - 1));
            data[dx][dz] = (it != G::chunks.end()) ? it->second : nullptr;
            if (!data[dx][dz]) allLoaded = false;
        }
    }

    Block get(int wx, int wy, int wz) const {
        if (wy < RY0 || wy >= RY1) return Block::AIR;
        int cx = toChunk(wx), cz = toChunk(wz);
        int dx = cx - baseCx, dz = cz - baseCz;
        if (dx < 0 || dx > 2 || dz < 0 || dz > 2) return Block::AIR;
        G::ChunkData* cd = data[dx][dz].get();
        if (!cd) return Block::AIR;
        return (Block)cd->blocks[chunkBlockIndex(localChunk(wx), wy, localChunk(wz))];
    }

    // ★ 新增：读相邻格的光照（面亮度用这个，不用方块自身的）
    uint8_t getLight(int wx, int wy, int wz) const {
        if (wy >= RY1) return 15;                 // 世界顶之上 = 天空
        if (wy < RY0)  return 0;
        int cx = toChunk(wx), cz = toChunk(wz);
        int dx = cx - baseCx, dz = cz - baseCz;
        if (dx < 0 || dx > 2 || dz < 0 || dz > 2) return 15; // 缓存外当天空，避免黑缝
        G::ChunkData* cd = data[dx][dz].get();
        if (!cd) return 15;
        return cd->lightMap[chunkBlockIndex(localChunk(wx), wy, localChunk(wz))];
    }
};

static float computeAO(const ChunkCache& cc, int x, int y, int z, int fx, int fy, int fz) {
    int s1 = isOpaqueBlock(cc.get(x + fx, y + fy, z + fz)) ? 1 : 0;
    int s2 = isOpaqueBlock(cc.get(x + fx, y, z + fz)) ? 1 : 0;
    int s3 = isOpaqueBlock(cc.get(x, y + fy, z + fz)) ? 1 : 0;
    int v = s1 + s2 + s3;
    if (v >= 2) return 0.4f;
    return 1.0f - 0.15f * v;
}

static bool buildChunkMeshCPU(int cx, int cz, bool opaquePass, MeshData& out) {
    ChunkCache cc;
    cc.load(cx, cz);
    if (!cc.allLoaded) return false;

    int wx0 = cx * CHUNK_SIZE, wz0 = cz * CHUNK_SIZE;
    for (int lx = 0; lx < CHUNK_SIZE; lx++) for (int lz = 0; lz < CHUNK_SIZE; lz++) {
        int wx = wx0 + lx, wz = wz0 + lz;
        for (int y = RY0; y < RY1; y++) {
            Block b = cc.get(wx, y, wz);
            if (b == Block::AIR) continue;
            bool trans = isTransparent(b);
            if (opaquePass && trans) continue;
            if (!opaquePass && !trans) continue;

            BlockInfo& bi = g_blockInfo[(int)b];
            float baseR = bi.r / 255.0f, baseG = bi.g / 255.0f, baseB = bi.b / 255.0f;

            for (int f = 0; f < 6; f++) {
                int nx = wx + FACE_DIRS[f][0];
                int ny = y  + FACE_DIRS[f][1];
                int nz = wz + FACE_DIRS[f][2];
                Block nb = cc.get(nx, ny, nz);
                if (!isTransparent(nb)) continue;
                if (nb == b) continue;

                // ★ 核心：面亮度 = 相邻透明格的光，不是方块自身的
                float faceLight = cc.getLight(nx, ny, nz) / 15.0f;

                uint32_t baseIdx = (uint32_t)out.vertices.size();
                float ao = computeAO(cc, wx, y, wz,
                                     FACE_DIRS[f][0], FACE_DIRS[f][1], FACE_DIRS[f][2]);
                float faceShade = (f == 2) ? 1.0f : (f == 3) ? 0.55f : 0.82f;
                float finalShade = ao * faceShade;
                uint8_t texLayerByte = bi.tex[f];
                float texLayerF = (texLayerByte == TEX_NONE) ? -1.0f : (float)texLayerByte;

                for (int v = 0; v < 4; v++) {
                    Vertex vert;
                    vert.pos = XMFLOAT3(
                        (float)(wx + FACE_VERTS[f][v][0]),
                        (float)(y  + FACE_VERTS[f][v][1]),
                        (float)(wz + FACE_VERTS[f][v][2]));
                    vert.normal = XMFLOAT3(
                        (float)FACE_DIRS[f][0],
                        (float)FACE_DIRS[f][1],
                        (float)FACE_DIRS[f][2]);
                    vert.color = XMFLOAT3(baseR, baseG, baseB);
                    vert.uv = XMFLOAT2(FACE_UVS[v][0], FACE_UVS[v][1]);
                    vert.texLayer = texLayerF;
                    vert.shade = finalShade;
                    vert.light = faceLight;
                    out.vertices.push_back(vert);
                }
                out.indices.push_back(baseIdx + 0);
                out.indices.push_back(baseIdx + 1);
                out.indices.push_back(baseIdx + 2);
                out.indices.push_back(baseIdx + 0);
                out.indices.push_back(baseIdx + 2);
                out.indices.push_back(baseIdx + 3);
            }
        }
    }
    return true;
}

// ============================================================
// Section 8. D3D11 资源
// ============================================================
struct ChunkMesh {
    ComPtr<ID3D11Buffer> vb;
    ComPtr<ID3D11Buffer> ib;
    uint32_t indexCount = 0;
    bool     valid = false;
};
struct ActiveChunk {
    ChunkMesh opaque;
    ChunkMesh trans;
};

// ★ 粒子顶点结构（必须在 initD3D 之前定义）
struct ParticleVertex {
    XMFLOAT3 center;
    float    size;
    XMFLOAT2 corner;
    XMFLOAT3 color;
    float    alpha;
};

static ComPtr<ID3D11Device>            g_device;
static ComPtr<ID3D11DeviceContext>     g_context;
static ComPtr<IDXGISwapChain>          g_swapChain;
static ComPtr<ID3D11RenderTargetView>  g_rtv;
static ComPtr<ID3D11DepthStencilView>  g_dsv;
static ComPtr<ID3D11Texture2D>         g_depthTex;

static ComPtr<ID3D11VertexShader>      g_vs;
static ComPtr<ID3D11PixelShader>       g_ps;
static ComPtr<ID3D11PixelShader>       g_psTrans;
static ComPtr<ID3D11InputLayout>       g_inputLayout;
static ComPtr<ID3D11Buffer>            g_cbuffer;

static ComPtr<ID3D11Texture2D>          g_texArray;
static ComPtr<ID3D11ShaderResourceView> g_texArraySRV;
static ComPtr<ID3D11SamplerState>       g_sampler;

static ComPtr<ID3D11DepthStencilState> g_dssOpaque;
static ComPtr<ID3D11DepthStencilState> g_dssTrans;
static ComPtr<ID3D11BlendState>        g_blendState;
static ComPtr<ID3D11RasterizerState>   g_rasterState;

// ★ 后处理资源
static ComPtr<ID3D11Texture2D>          g_offscreenTex;
static ComPtr<ID3D11RenderTargetView>   g_offscreenRTV;
static ComPtr<ID3D11ShaderResourceView> g_offscreenSRV;
static ComPtr<ID3D11Texture2D>          g_offscreenDepthTex;
static ComPtr<ID3D11DepthStencilView>   g_offscreenDSV;
static ComPtr<ID3D11ShaderResourceView> g_offscreenDepthSRV;

static ComPtr<ID3D11VertexShader>       g_fsVS;
static ComPtr<ID3D11PixelShader>        g_fsPS;
static ComPtr<ID3D11SamplerState>       g_fsSampler;
static ComPtr<ID3D11Buffer>             g_fsVB;

// ★ 太阳阴影 + 物理天空（借鉴自 J2\e1\hlsl_test 的 main.hlsl / sky.hlsl / fullscreen.hlsl）
static const int                        SHADOW_SIZE = 2048;
static ComPtr<ID3D11Texture2D>          g_shadowTex;
static ComPtr<ID3D11DepthStencilView>   g_shadowDSV;
static ComPtr<ID3D11ShaderResourceView> g_shadowSRV;
static ComPtr<ID3D11SamplerState>       g_shadowSampler;
static ComPtr<ID3D11Buffer>             g_sunCB;
static ComPtr<ID3D11VertexShader>       g_skyVS;
static ComPtr<ID3D11PixelShader>        g_skyPS;
static ComPtr<ID3D11Texture2D>          g_cloudTex;
static ComPtr<ID3D11RenderTargetView>   g_cloudRTV;
static ComPtr<ID3D11ShaderResourceView> g_cloudSRV;
static ComPtr<ID3D11PixelShader>        g_cloudPS;
static ComPtr<ID3D11PixelShader>        g_compPS;

// ★ 云影：俯视光学厚度图
static const int                        CS_SIZE = 160;
static ComPtr<ID3D11Texture2D>          g_csTex;
static ComPtr<ID3D11RenderTargetView>   g_csRTV;
static ComPtr<ID3D11ShaderResourceView> g_csSRV;
static ComPtr<ID3D11PixelShader>        g_csPS;
static int                              g_csFrame = 0;
static bool                             g_shadowsEnabled = true;

// ★ 控制台 / 昼夜时间（照抄参考工程的做法：` 开控制台，/time set 0-24）
static bool             g_consoleOpen = false;
static bool             g_helpOpen = false;      // alt+ctrl+L 控制台说明
static char             g_consoleText[160] = "";
static float            g_timeOfDay = 9.0f;      // 0=午夜 6=日出 12=正午 18=日落
static std::vector<std::string> g_cmdLog;
static double           g_prevFrameTime = -1.0;

// ★ 控制台 /cl mak：在当前空域快速演变出一朵指定形态的积雨云
static bool  g_stormOn = false;
static float g_stormT0 = 0.0f;        // 触发时刻（秒）
static float g_stormScaleK = 1.0f;    // γ0.65 / β1.15 / α1.65
static float g_stormVst = 1.85f;      // 垂直拉伸
static float g_stormAnvil = 0.10f;    // 砧状强度
static float g_stormHold = 90.0f;     // 保持多少秒后回落
static float g_renderTimeNow = 0.0f;  // 当前时钟（execConsoleLine 要用）

static ComPtr<ID2D1Factory>          g_d2dFactory;
static ComPtr<IDWriteFactory>        g_dwFactory;
static ComPtr<IDWriteTextFormat>     g_textFormat;
static ComPtr<IDWriteTextFormat>     g_textFormatBottom;
static bool                          g_d2dAvailable = false;

// ★ 粒子资源
static ComPtr<ID3D11Buffer>            g_particleVB;
static ComPtr<ID3D11Buffer>            g_particleIB;
static ComPtr<ID3D11VertexShader>      g_particleVS;
static ComPtr<ID3D11PixelShader>       g_particlePS;
static ComPtr<ID3D11InputLayout>       g_particleLayout;
static ComPtr<ID3D11RasterizerState>   g_rasterNoCull;

static unordered_map<uint64_t, ActiveChunk> g_activeMeshes;
static mutex g_meshMutex;

static unordered_set<uint64_t> g_meshesToRebuild;
static mutex                   g_rebuildMutex;

static bool uploadMeshToGPU(const MeshData& m, ChunkMesh& out) {
    if (m.vertices.empty() || m.indices.empty()) { out.valid = false; return false; }
    if (!g_device) return false;

    D3D11_BUFFER_DESC vbd = {};
    vbd.Usage = D3D11_USAGE_IMMUTABLE;
    vbd.ByteWidth = (UINT)(m.vertices.size() * sizeof(Vertex));
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vd = {};
    vd.pSysMem = m.vertices.data();
    if (FAILED(g_device->CreateBuffer(&vbd, &vd, out.vb.ReleaseAndGetAddressOf())))
        return false;

    D3D11_BUFFER_DESC ibd = {};
    ibd.Usage = D3D11_USAGE_IMMUTABLE;
    ibd.ByteWidth = (UINT)(m.indices.size() * sizeof(uint32_t));
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA id = {};
    id.pSysMem = m.indices.data();
    if (FAILED(g_device->CreateBuffer(&ibd, &id, out.ib.ReleaseAndGetAddressOf())))
        return false;

    out.indexCount = (uint32_t)m.indices.size();
    out.valid = true;
    return true;
}

static bool rebuildChunkMesh(int cx, int cz) {
    MeshData om, tm;
    if (!buildChunkMeshCPU(cx, cz, true, om)) return false;
    if (!buildChunkMeshCPU(cx, cz, false, tm)) return false;

    lock_guard<mutex> lk(g_meshMutex);
    uint64_t key = chunkKey(cx, cz);
    ActiveChunk& ac = g_activeMeshes[key];
    uploadMeshToGPU(om, ac.opaque);
    uploadMeshToGPU(tm, ac.trans);
    return true;
}

static void releaseChunkMesh(int cx, int cz) {
    lock_guard<mutex> lk(g_meshMutex);
    g_activeMeshes.erase(chunkKey(cx, cz));
}

static void markMeshDirty(int cx, int cz) {
    lock_guard<mutex> lk(g_rebuildMutex);
    g_meshesToRebuild.insert(chunkKey(cx, cz));
}

static void markChunksDirtyAround(int wx, int wy, int wz) {
    (void)wy;
    int cx = toChunk(wx), cz = toChunk(wz);
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        int nx = cx + dx, nz = cz + dz;
        shared_ptr<G::ChunkData> cd;
        {
            lock_guard<mutex> lk(G::chunksMutex);
            auto it = G::chunks.find(chunkKey(nx, nz));
            if (it == G::chunks.end()) continue;
            cd = it->second;
        }
        CalculateLightBFS(*cd, nx, nz);   // ★ 先重算光，再建网格
        if (!rebuildChunkMesh(nx, nz)) markMeshDirty(nx, nz);
    }
}

// ============================================================
// Section 9. 着色器
// ============================================================
struct PerFrameCB {
    XMMATRIX world;
    XMMATRIX view;
    XMMATRIX proj;
    XMFLOAT3 lightDir;   float pad1;
    XMFLOAT3 lightColor; float pad2;
    XMFLOAT3 ambientColor; float pad3;
    XMFLOAT3 cameraPos;  float pad4;
    float    depthFadeStart;  float pad5;
    float    depthFadeEnd;    float pad6;
    XMFLOAT3 cameraRight; float pad7;
    XMFLOAT3 cameraUp;    float pad8;
    
    // ★ 核心：新增大气与雾效参数（严格 16 字节对齐）
    XMFLOAT3 skyZenithColor; float fogDensity;   // 天顶色 + 雾浓度
    XMFLOAT3 skyHorizonColor; float godRayIntensity; // 地平线色 + 丁达尔强度
};

// ★ 太阳/阴影/大气参数（b1），与 PerFrameCB 分开，避免动到粒子等已有布局
struct SunCB {
    XMMATRIX sunVP;
    XMFLOAT4 shadowParams;    // x=启用 y=1/尺寸 z=深度偏置 w=PCF 半径(texel)
    XMFLOAT4 sunDir;          // xyz=指向太阳 w=太阳角半径 cos
    XMFLOAT4 sunIrradiance;   // rgb=太阳辐照度 a=曝光
    XMFLOAT4 ambientSky;      // rgb=天光
    XMFLOAT4 ambientGround;   // rgb=地面反照
    XMFLOAT4 fogParams;       // x=起点 y=跨度 z=高度衰减 w=强度
    XMFLOAT4 skyTint;         // rgb=Mod 天空色 a=染色强度
    XMFLOAT4 screenInfo;      // xy=1/宽高 z=宽高比 w=tan(fov/2)
    XMFLOAT4 misc;            // x=时间 y=云量 z=消光 w=密度
    XMFLOAT4 misc2;           // x=near y=far z=云底 w=云顶
    XMFLOAT4 cloudShape;      // x=细胞尺度 y=垂直拉伸 z=砧状强度 w=鼓包强度
    XMFLOAT4 celestial;       // xyz=真实太阳方向 w=夜晚程度(0昼1夜)
    XMFLOAT4 cloudShadow;     // xy=中心XZ z=半径 w=启用
};

// ================= ★ 预编译着色器 =================
// 构建时用 fxc 生成 .cso，作为 RCDATA 嵌进 exe；运行时直接建 shader，不再现场 D3DCompile
// （原来现场编译要好几秒，就是启动黑屏半天的原因）
#define IDR_SHADER_VS_MAIN        201
#define IDR_SHADER_PS_MAIN        202
#define IDR_SHADER_PS_TRANS       203
#define IDR_SHADER_VS_SKY         204
#define IDR_SHADER_PS_SKY         205
#define IDR_SHADER_PS_CLOUD       206
#define IDR_SHADER_PS_CLOUDSHADOW 207
#define IDR_SHADER_VS_FULL        208
#define IDR_SHADER_PS_FULL        209
#define IDR_SHADER_PS_COMP        210
#define IDR_SHADER_VS_PARTICLE    211
#define IDR_SHADER_PS_PARTICLE    212

static int g_prebuiltShaderCount = 0;

static bool loadShaderResource(int id, ID3DBlob** out) {
    if (!out) return false;
    *out = nullptr;
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC hr = FindResourceW(mod, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!hr) return false;
    HGLOBAL hg = LoadResource(mod, hr);
    if (!hg) return false;
    void* data = LockResource(hg);
    DWORD size = SizeofResource(mod, hr);
    if (!data || !size) return false;
    if (FAILED(D3DCreateBlob(size, out))) return false;
    memcpy((*out)->GetBufferPointer(), data, size);
    g_prebuiltShaderCount++;
    return true;
}

// 先找预编译资源；找不到才退回现场编译（保证没有 .res 时也能跑）
static ID3DBlob* getShaderBlob(int id, const char* src, const char* entry, const char* target) {
    ID3DBlob* blob = nullptr;
    if (loadShaderResource(id, &blob)) return blob;
    ID3DBlob* err = nullptr;
    HRESULT h = D3DCompile(src, strlen(src), nullptr, nullptr, nullptr, entry, target, 0, 0, &blob, &err);
    if (FAILED(h)) {
        printf("[ERR] Compile %s: %s\n", entry, err ? (char*)err->GetBufferPointer() : "?");
        if (blob) { blob->Release(); blob = nullptr; }
    }
    if (err) err->Release();
    return blob;
}

// ★ 粒子着色器
static const char* g_particleShaderSource = R"(
cbuffer PerFrameCB : register(b0) {
    row_major matrix gWorld;
    row_major matrix gView;
    row_major matrix gProj;
    float3 gLightDir;    float gPad1;
    float3 gLightColor;  float gPad2;
    float3 gAmbientColor; float gPad3;
    float3 gCameraPos;   float gPad4;
    float  gDepthFadeStart; float gPad5;
    float  gDepthFadeEnd;   float gPad6;
    float3 gCameraRight; float gPad7;
    float3 gCameraUp;    float gPad8;
    // ★ 补全后面新增的变量，防止读取越界
    float3 gSkyZenith;   float gFogDensity;
    float3 gSkyHorizon;  float gGodRayIntensity;
};

struct VSIn {
    float3 center : POSITION;
    float  size   : SIZE;
    float2 corner : CORNER;
    float3 color  : COLOR;
    float  alpha  : ALPHA;
};

struct VSOut {
    float4 pos   : SV_POSITION;
    float3 color : COLOR;
    float  alpha : ALPHA;
};

VSOut VSParticle(VSIn input) {
    VSOut o;
    float3 worldPos = input.center
                    + (gCameraRight * input.corner.x
                     + gCameraUp    * input.corner.y) * input.size;
    o.pos = mul(mul(float4(worldPos, 1.0), gView), gProj);
    o.color = input.color;
    o.alpha = input.alpha;
    return o;
}

float4 PSParticle(VSOut input) : SV_TARGET {
    return float4(input.color, input.alpha);
}
)";

static const char* g_fullscreenShaderSource = R"(
Texture2D gScreenTexture : register(t0);
Texture2D gCloudTex      : register(t1);
SamplerState gSampler : register(s0);

// 与主着色器同布局：只需要 a 通道的曝光值
cbuffer SunCB : register(b1) {
    row_major matrix gSunVP;
    float4 gShadowParams;
    float4 gSunDir;
    float4 gSunIrradiance;   // a = 曝光
    float4 gAmbientSky;
    float4 gAmbientGround;
    float4 gFogParams;
    float4 gSkyTint;
    float4 gScreenInfo;
    float4 gMisc;
    float4 gMisc2;
    float4 gCloudShape;
    float4 gCelestial;
    float4 gCloudShadow;
};

struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSOut VSFullscreen(uint id : SV_VertexID) {
    VSOut o;
    // 利用顶点 ID 生成全屏三角形（不用传 VB）
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float3 ACESFilm(float3 x) {
    float a = 2.51f;
    float b = 0.03f;
    float c = 2.43f;
    float d = 0.59f;
    float e = 0.14f;
    return saturate((x*(a*x+b))/(x*(c*x+d)+e));
}

// 把半分辨率的云合成到主画面上（alpha 混合）
float4 PSCloudComposite(VSOut input) : SV_TARGET {
    return gCloudTex.Sample(gSampler, input.uv);
}

float4 PSFullscreen(VSOut input) : SV_TARGET {
    float3 c = gScreenTexture.Sample(gSampler, input.uv).rgb;

    // 曝光 → ACES 胶片曲线 → sRGB
    c = max(c, 0.0) * max(gSunIrradiance.a, 0.05);
    float3 m = ACESFilm(c);
    m = pow(saturate(m), 1.0f / 2.2f);

    // 轻微提饱和 + 一点点提亮，压住死黑
    float lum = dot(m, float3(0.2126f, 0.7152f, 0.0722f));
    m = lerp(float3(lum, lum, lum), m, 1.12f);
    m = saturate(m + 0.010f * (1.0f - m));
    return float4(m, 1.0f);
}
)";

static const char* g_shaderSource = R"(
cbuffer PerFrameCB : register(b0) {
    row_major matrix gWorld;
    row_major matrix gView;
    row_major matrix gProj;
    float3 gLightDir;    float gPad1;
    float3 gLightColor;  float gPad2;
    float3 gAmbientColor; float gPad3;
    float3 gCameraPos;   float gPad4;
    float  gDepthFadeStart; float gPad5;
    float  gDepthFadeEnd;   float gPad6;
    float3 gCameraRight; float gPad7;
    float3 gCameraUp;    float gPad8;
    
    float3 gSkyZenith;   float gFogDensity;
    float3 gSkyHorizon;  float gGodRayIntensity;
};

Texture2DArray gTexArray : register(t0);
SamplerState   gSampler  : register(s0);

// ================= 太阳阴影 / 大气（b1，借鉴 hlsl_test） =================
cbuffer SunCB : register(b1) {
    row_major matrix gSunVP;
    float4 gShadowParams;    // x=启用 y=1/尺寸 z=偏置 w=PCF半径
    float4 gSunDir;          // xyz=指向太阳 w=日盘角半径cos
    float4 gSunIrradiance;   // rgb=辐照度 a=曝光
    float4 gAmbientSky;
    float4 gAmbientGround;
    float4 gFogParams;       // x=起点 y=跨度 z=高度衰减 w=强度
    float4 gSkyTint;
    float4 gScreenInfo;      // xy=1/宽高 z=宽高比 w=tan(fov/2)
    float4 gMisc;            // x=时间 y=云量 z=消光 w=密度
    float4 gMisc2;           // x=near y=far z=云底 w=云顶
    float4 gCloudShape;      // x=细胞尺度 y=垂直拉伸 z=砧状强度 w=鼓包强度
    float4 gCelestial;       // xyz=真实太阳方向 w=夜晚程度
    float4 gCloudShadow;     // xy=中心XZ z=半径 w=启用
};
Texture2D<float>       gShadowMap  : register(t1);
SamplerComparisonState gShadowSamp : register(s1);
Texture2D<float>       gSceneDepth : register(t3);   // 场景深度（云的遮挡裁剪）
Texture2D<float>       gCloudShadowTex : register(t4); // 俯视云影图

static const float  ATM_HR = 8.0;
static const float  ATM_HM = 1.2;
static const float3 ATM_BR = float3(0.0058, 0.0135, 0.0331);
static const float  ATM_BM = 0.0022;
static const float3 ATM_BO = float3(0.00065, 0.001881, 0.000085);
static const float  ATM_G  = 0.760;

float atmAirmass(float mu) {
    mu = max(mu, 0.0);
    // 地平线处光程会趋于无穷，实测会被拉成一片死白；这里按经验钳到 7
    return min(0.99 / (mu + 0.025 * exp(-11.0 * mu)), 7.0);
}

// 解析单次散射天空：雾色也用这一份，远景与天际线天然无缝
float3 skyColor(float3 dir) {
    float3 sunDir = normalize(gCelestial.xyz);   // 真正的太阳（夜间为地平线以下，用于昼夜判断）
    float  cosT   = dot(dir, sunDir);
    float3 tau0   = ATM_BR * ATM_HR + ATM_BM * ATM_HM * 1.15 + ATM_BO * 6.3;
    float3 tSun   = exp(-tau0 * atmAirmass(sunDir.y));
    float3 Tv     = exp(-tau0 * atmAirmass(max(dir.y, 0.0)));

    float phR = 3.0 / (16.0 * 3.14159265) * (1.0 + cosT * cosT);
    float den = 1.0 + ATM_G * ATM_G - 2.0 * ATM_G * cosT;
    float phM = (1.0 - ATM_G * ATM_G) / (4.0 * 3.14159265 * pow(max(den, 1e-4), 1.5));

    float3 densR = ATM_BR * ATM_HR;
    float3 densM = ATM_BM * ATM_HM;
    // 不做 /ext 归一：那会把地平线推到偏红发白，天顶反而压不蓝
    const float SKY_GAIN = 44.0;
    float3 s = (densR * phR + densM * phM) * (1.0 - Tv) * tSun * SKY_GAIN;
    s += (densR + densM) * tSun * SKY_GAIN * 0.008;

    // 太阳已被移除：天空只保留大气散射的渐变，不再画日盘与日晕
    float  dayAmt = saturate(sunDir.y * 7.0 + 0.50);
    float3 night  = float3(0.004, 0.010, 0.028) * (0.55 + 0.45 * saturate(dir.y));
    s = s * dayAmt + night * (1.0 - dayAmt);

    float below = smoothstep(0.0, -0.06, dir.y);
    s = lerp(s, s * 0.55 + gAmbientGround.rgb * 0.25, below);

    // 日盘 / 月盘：低饱和，绝不给血红
    float nightK = saturate(gCelestial.w);
    float cosS = dot(dir, sunDir);
    float cosM = dot(dir, -sunDir);
    s += float3(1.00, 0.98, 0.94) * smoothstep(0.99955, 0.99975, cosS) * 5.0 * (1.0 - nightK);
    s += float3(0.80, 0.85, 0.95) * smoothstep(0.99975, 0.99988, cosM) * 1.6 * nightK;

    s *= lerp(float3(1.0, 1.0, 1.0), gSkyTint.rgb, gSkyTint.a);

    // 天空偏白、别那么蓝：去饱和 + 提亮
    float sl2 = dot(s, float3(0.2126, 0.7152, 0.0722));
    s = lerp(s, float3(sl2, sl2, sl2) * float3(1.0, 1.03, 1.08), 0.62);
    s *= 1.22;

    // 朝霞/晚霞：必须放在去饱和之后，否则会被那 62% 的灰度混合直接洗掉
    float duskAmt = saturate((0.22 - abs(sunDir.y)) * 5.0);
    float sunSide = saturate(cosS * 0.5 + 0.5);
    // ① 全局暖调：整个天空在低太阳角时略微偏暖（不依赖朝向）
    s *= lerp(float3(1.0, 1.0, 1.0), float3(1.12, 0.97, 0.90), duskAmt * 1.15);
    // ② 朝太阳一侧再叠一层暗金晕
    s += float3(1.00, 0.84, 0.60) * duskAmt * pow(sunSide, 2.5) * 0.20;

    // ★ 严重阉割红调：只压"红压过绿蓝"的情况，蓝/灰天空不受影响（放宽到 1.40 让晚霞有点红）
    float other = max(s.g, s.b);
    if (s.r > other) s.r = min(s.r, other * 1.40 + 0.010);
    // 夜里再额外压一次，杜绝暗红
    float nightDim = saturate(gCelestial.w);
    float lumN = dot(s, float3(0.30, 0.36, 0.34));
    s = lerp(s, lumN.xxx, nightDim * 0.35);

    return max(s, 0.0);
}

// 5-tap PCF + 斜率缩放偏置
float sampleShadow(float3 wp, float3 N) {
    if (gShadowParams.x < 0.5) return 1.0;
    float4 sp  = mul(float4(wp, 1.0), gSunVP);
    float3 ndc = sp.xyz / sp.w;
    float2 uv  = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0) return 1.0;

    float ndl  = saturate(dot(N, normalize(gSunDir.xyz)));
    float bias = gShadowParams.z * (1.0 + 4.0 * (1.0 - ndl)) + gShadowParams.y * 1.5;
    float2 texel = gShadowParams.y * gShadowParams.w;

    float s = gShadowMap.SampleCmpLevelZero(gShadowSamp, uv, ndc.z - bias);
    [unroll] for (int i = 0; i < 4; i++) {
        float2 o = float2((i == 0) ? 1.0 : (i == 1) ? -1.0 : 0.0,
                          (i == 2) ? 1.0 : (i == 3) ? -1.0 : 0.0) * texel;
        s += gShadowMap.SampleCmpLevelZero(gShadowSamp, uv + o, ndc.z - bias);
    }
    return s * 0.2;
}

struct VSIn {
    float3 pos      : POSITION;
    float3 normal   : NORMAL;
    float3 color    : COLOR;
    float2 uv       : TEXCOORD0;
    float  texLayer : TEXLAYER;
    float  shade    : SHADE;
    float  light    : LIGHT;    // ★ 必须要有这个，和 C++ 端 LIGHT 对应
};

struct VSOut {
    float4 pos      : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 normal   : TEXCOORD1;
    float3 color    : COLOR;
    float2 uv       : TEXCOORD2;
    float  texLayer : TEXCOORD3;
    float  shade    : TEXCOORD4;
    float  light    : TEXCOORD5; // ★ 必须要有这个，用于传递给像素着色器
};

VSOut VSMain(VSIn input) {
    VSOut o;
    float4 wp = mul(float4(input.pos, 1.0), gWorld);
    o.worldPos = wp.xyz;
    o.pos = mul(mul(wp, gView), gProj);
    o.normal = input.normal;
    o.color = input.color;
    o.uv = input.uv;
    o.texLayer = input.texLayer;
    o.shade = input.shade;
    o.light = input.light;       // ★ 必须要有这一行！把光照传给下一步
    return o;
}

float3 applyLight(VSOut input) {
    float3 N = normalize(input.normal);
    float3 L = normalize(gSunDir.xyz);
    float3 V = normalize(gCameraPos - input.worldPos);

    float3 albedo = input.texLayer >= 0.0
        ? gTexArray.Sample(gSampler, float3(input.uv, input.texLayer)).rgb
        : input.color;
    float ao = saturate(input.shade);
    albedo *= (0.72 + 0.28 * ao);

    // ---- 太阳直射 + 阴影 ----
    float ndlRaw = dot(N, L);
    float sh = sampleShadow(input.worldPos, N);
    sh = lerp(1.0, sh, saturate(L.y * 6.0));           // 掠射角淡出，压掉自阴影花纹
    float ndl = saturate((ndlRaw + 0.18) / 1.18);      // wrapped diffuse：没有纯黑面

    // ---- 云影：地面点沿太阳方向投到云底，取那一点的透射率 ----
    float cloudSh = 1.0;
    if (gCloudShadow.w > 0.5) {
        float3 sunL = normalize(gSunDir.xyz);
        float hAbove = max(gMisc2.z - input.worldPos.y, 1.0);
        float2 proj = input.worldPos.xz + sunL.xz * (hAbove / max(sunL.y, 0.20));
        float2 cuv = (proj - gCloudShadow.xy) / max(gCloudShadow.z, 1.0) * 0.5 + 0.5;
        if (cuv.x > 0.0 && cuv.x < 1.0 && cuv.y > 0.0 && cuv.y < 1.0)
            cloudSh = gCloudShadowTex.SampleLevel(gSampler, cuv, 0).r;
    }

    // ---- 体素光：天空=1，洞穴压到 0.4 ----
    float lv = saturate(input.light);
    float lightScale = 0.40 + 0.60 * pow(lv, 1.25);

    // ---- 天光 / 地面反照 ----
    float skyUp = saturate(N.y * 0.5 + 0.5);
    float3 E = lerp(gAmbientGround.rgb, gAmbientSky.rgb, skyUp);

    float3 lit = albedo * (gSunIrradiance.rgb * ndl * sh * cloudSh + E * (0.40 + 0.60 * ao)) * lightScale;

    // ---- 石块上的细高光 ----
    float3 H = normalize(L + V);
    float spec = pow(saturate(dot(N, H)), 28.0) * step(0.02, ndlRaw) * sh;
    lit += gSunIrradiance.rgb * spec * 0.08;

    // ---- 距离雾 + 高度雾：雾色取天空，远景与天际线无缝 ----
    float dist = length(input.worldPos - gCameraPos);
    float t = saturate((dist - gFogParams.x) / max(gFogParams.y, 1.0));
    float fogMix = t * t;
    float hFog = exp(-max(input.worldPos.y, 0.0) / max(gFogParams.z, 1.0));
    fogMix = saturate(fogMix + 0.05 * hFog * t);
    float3 viewDir = normalize(input.worldPos - gCameraPos);
    float3 fogCol = skyColor(float3(viewDir.x, max(viewDir.y, 0.10), viewDir.z));
    lit = lerp(lit, fogCol, fogMix * gFogParams.w);
    return lit;
}
float4 PSMain(VSOut input) : SV_TARGET {
    return float4(applyLight(input), 1.0);
}

float4 PSTrans(VSOut input) : SV_TARGET {
    return float4(applyLight(input), 0.7);
}

// ================= 天空（全屏，先于几何绘制） =================
struct VSOutSky { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
VSOutSky VSSky(uint id : SV_VertexID) {
    VSOutSky o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}
)" R"(
// ================= 体积云（移植自 hlsl_test/main.hlsl 的 PSMainCloud，砍到 26 步） =================
float chash13(float3 p) {
    p = frac(p * 0.3183099 + float3(0.1, 0.2, 0.3));
    p *= 17.0;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float cnoise3(float3 p) {
    float3 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = lerp(chash13(i),                 chash13(i + float3(1,0,0)), f.x);
    float b = lerp(chash13(i + float3(0,1,0)), chash13(i + float3(1,1,0)), f.x);
    float c = lerp(chash13(i + float3(0,0,1)), chash13(i + float3(1,0,1)), f.x);
    float d = lerp(chash13(i + float3(0,1,1)), chash13(i + float3(1,1,1)), f.x);
    return lerp(lerp(a, b, f.y), lerp(c, d, f.y), f.z);
}
float cfbm(float3 p) {
    float s = 0.0, a = 0.5, n = 0.0;
    [unroll] for (int k = 0; k < 3; k++) { s += cnoise3(p) * a; n += a; a *= 0.5; p = p * 2.03 + 17.3; }
    return s / n;
}
float cfbm2(float3 p) { return (cnoise3(p) + 0.5 * cnoise3(p * 2.03 + 17.3)) / 1.5; }

// ---- 花椰菜轮廓的核心：Worley 细胞噪声 ----
// 细胞内部亮、细胞之间凹陷，叠到密度场里就得到一颗颗鼓包
float3 chash33(float3 p) {
    p = frac(p * float3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return frac((p.xxy + p.yxx) * p.zyx);
}
float worley(float3 p) {
    float3 i = floor(p), f = frac(p);
    float d = 1.0e9;
    [unroll] for (int z = 0; z < 2; z++)
    [unroll] for (int y = 0; y < 2; y++)
    [unroll] for (int x = 0; x < 2; x++) {
        float3 o = float3((float)x, (float)y, (float)z);
        float3 r = o + chash33(i + o) - f;
        d = min(d, dot(r, r));
    }
    return sqrt(d);
}

// 云层板内的密度：域扭曲 + 双层鼓包 + 砧状层 + 垂直剖面
// gCloudShape: x=细胞尺度 y=垂直拉伸 z=砧状强度 w=鼓包强度
float cloudDensity(float3 p, out float hOut) {
    hOut = 0.0;
    if (p.y < gMisc2.z) return 0.0;

    float3 q = p * 0.0022;
    q.y *= gCloudShape.y;                  // >1 = 柱状高耸，<1 = 扁平层云
    q.xz += gMisc.x * float2(0.030, 0.018);
    q.y  += gMisc.x * 0.0015;

    // 域扭曲：幅度跟特征尺度匹配，太大就会把噪声折成长条
    float3 w = float3(cnoise3(q * 0.9 + 5.0),
                      cnoise3(q * 0.9 + 19.0),
                      cnoise3(q * 0.9 + 47.0));
    float3 qw = q + (w - 0.5) * 0.55;

    // ★ 每列自己的云顶：低频噪声决定这一列能长多高。
    //   有的列只有几十格厚（碎块），有的长到几百格（对流塔），
    //   于是云顶天然高低起伏，而不是把 400~1024 整层塞满
    float colT  = saturate(cnoise3(float3(qw.x * 0.52, 7.3, qw.z * 0.52)));
    float colTop = gMisc2.z + (gMisc2.w - gMisc2.z) * (0.06 + 0.94 * pow(colT, 1.7));
    float h = (p.y - gMisc2.z) / max(colTop - gMisc2.z, 1.0);
    if (h <= 0.0 || h >= 1.0) return 0.0;
    hOut = h;

    float cov = gMisc.y;
    // 阈值加一点低频扰动：云量变化时是"这里先长、那里后长"
    cov += (cnoise3(qw * 0.45 + 71.0) - 0.5) * 0.14;
    // 边界要"硬"：过渡带 0.06 宽，轮廓才立得住
    float d = smoothstep(1.0 - cov, 1.0 - cov + 0.06, cfbm(qw));

    // 关键：在等值面附近用噪声把边界顶出去/收回来 → 连通云块长满鼓包
    float edge = 4.0 * d * (1.0 - d);
    float lumpK = gCloudShape.w * (0.55 + 0.90 * colT);   // 高塔鼓包更凶，碎块更圆

    // 主鼓包（Worley 细胞）
    float lob = 1.0 - saturate(worley(qw * gCloudShape.x) * 1.2);
    d = saturate(d + (lob - 0.5) * lumpK * edge);

    // 次级鼓包：更碎的一层，专门打散"圆球感"
    float lob2 = 1.0 - abs(cnoise3(qw * gCloudShape.x * 3.1 + 13.7) * 2.0 - 1.0);
    d = saturate(d + (lob2 - 0.5) * lumpK * 0.75 * edge);

    // 细侵蚀
    float det = cfbm2(qw * 4.0);
    d = saturate(d + (det - 0.5) * 0.55 * edge);

    // 砧状云：塔顶铺开的一层
    if (gCloudShape.z > 0.002) {
        float a = smoothstep(0.74, 0.88, h) * (1.0 - smoothstep(0.95, 1.0, h));
        float f = cfbm2(qw * 1.25 + 41.0);
        d = max(d, a * saturate(f * 1.6) * gCloudShape.z);
    }

    // 垂直剖面：底部渐入，顶部按本列 h 软收
    d *= smoothstep(0.0, 0.10, h);
    d *= 1.0 - smoothstep(0.62, 1.0, h);
    return max(d, 0.0) * gMisc.w;
}

// 轻量版本：给向日透射用。必须和 cloudDensity 用同一套域扭曲 + 同一套列高，
// 否则探针看到的是另一朵云，自阴影完全失效（云会白成一片）
float cloudDensityCheap(float3 p) {
    if (p.y < gMisc2.z) return 0.0;
    float3 q = p * 0.0022;
    q.y *= gCloudShape.y;
    q.xz += gMisc.x * float2(0.030, 0.018);
    q.y  += gMisc.x * 0.0015;
    float3 w = float3(cnoise3(q * 0.9 + 5.0),
                      cnoise3(q * 0.9 + 19.0),
                      cnoise3(q * 0.9 + 47.0));
    float3 qw = q + (w - 0.5) * 0.55;
    float colT  = saturate(cnoise3(float3(qw.x * 0.52, 7.3, qw.z * 0.52)));
    float colTop = gMisc2.z + (gMisc2.w - gMisc2.z) * (0.06 + 0.94 * pow(colT, 1.7));
    float h = (p.y - gMisc2.z) / max(colTop - gMisc2.z, 1.0);
    if (h <= 0.0 || h >= 1.0) return 0.0;
    float cov = gMisc.y + (cnoise3(qw * 0.45 + 71.0) - 0.5) * 0.14;
    float d = smoothstep(1.0 - cov, 1.0 - cov + 0.06, cfbm(qw));
    d *= smoothstep(0.0, 0.10, h);
    d *= 1.0 - smoothstep(0.62, 1.0, h);
    return max(d, 0.0) * gMisc.w;
}

// 朝太阳方向的透射（三步 Beer）
float cloudLight(float3 p, float3 sunDir) {
    float sh = 0.0, ls = 14.0;
    float3 lp = p + sunDir * ls * 0.5;
    [unroll] for (int k = 0; k < 3; k++) { sh += cloudDensityCheap(lp) * ls; lp += sunDir * ls; ls *= 2.2; }
    return exp(-sh * 0.075);
}

// ================= 俯视云影图：把云的光学厚度烘到一张小图 =================
float4 PSCloudShadow(VSOutSky input) : SV_TARGET {
    if (gCloudShadow.w < 0.5) return float4(1.0, 1.0, 1.0, 1.0);
    float2 world = gCloudShadow.xy + (input.uv * 2.0 - 1.0) * gCloudShadow.z;
    float dy = (gMisc2.w - gMisc2.z) / 12.0;
    float acc = 0.0;
    float yy = gMisc2.z + dy * 0.5;
    [unroll] for (int i = 0; i < 12; i++) {
        acc += cloudDensityCheap(float3(world.x, yy, world.y)) * dy;
        yy += dy;
    }
    float t = exp(-acc * 0.030);
    return float4(t, t, t, 1.0);
}

float4 PSSky(VSOutSky input) : SV_TARGET {
    float2 ndc = input.uv * 2.0 - 1.0;
    ndc.y = -ndc.y;
    float3 fwd = normalize(cross(gCameraRight, gCameraUp));
    float3 dir = normalize(gCameraRight * (ndc.x * gScreenInfo.w * gScreenInfo.z)
                         + gCameraUp    * (ndc.y * gScreenInfo.w)
                         + fwd);
    return float4(skyColor(dir), 1.0);
}

// ================= 体积云：半分辨率单独 pass =================
// 云本来就软，半分辨率肉眼几乎看不出差别，省下的算力全给步数和阴影
float4 PSCloud(VSOutSky input) : SV_TARGET {
    float2 ndc = input.uv * 2.0 - 1.0;
    ndc.y = -ndc.y;
    float3 fwd = normalize(cross(gCameraRight, gCameraUp));
    float3 dir = normalize(gCameraRight * (ndc.x * gScreenInfo.w * gScreenInfo.z)
                         + gCameraUp    * (ndc.y * gScreenInfo.w)
                         + fwd);

    // 相机在云层之上/之下/之中都能正确求交（原来只允许"云底以下"，飞到云上就整片消失）
    if (!(gMisc.y > 0.001)) return float4(0.0, 0.0, 0.0, 0.0);
    float3 ro = gCameraPos;
    if (abs(dir.y) < 1e-4) return float4(0.0, 0.0, 0.0, 0.0);   // 视线平行于云层

    float ta = (gMisc2.z - ro.y) / dir.y;
    float tb = (gMisc2.w - ro.y) / dir.y;
    float t0 = max(min(ta, tb), 0.0);
    float t1 = max(ta, tb);
    const float CFAR = 2600.0;
    t1 = min(t1, CFAR);
    t1 = min(t1, t0 + 1200.0);          // 掠射光线别无限穿：又慢又容易糊成一层膜

    // ★ 用场景深度裁剪：地形在云前面就真的挡住云，云也不会糊在地形上
    float dz = gSceneDepth.Load(int3((int2)(input.uv * float2(1.0 / gScreenInfo.x, 1.0 / gScreenInfo.y)), 0)).r;
    if (dz < 0.9999) {
        float n = gMisc2.x, f = gMisc2.y;
        float sceneZ = (n * f) / (f - dz * (f - n));      // 视轴深度
        sceneZ /= max(dot(dir, fwd), 0.05);               // 换算成沿射线距离
        t1 = min(t1, sceneZ);
    }

    if (t1 <= t0) return float4(0.0, 0.0, 0.0, 0.0);

    // 半分辨率下步数可以堆到两倍多
    int steps = (int)lerp(44.0, 88.0, saturate(1.0 - t0 / CFAR));
    float dt = (t1 - t0) / (float)steps;
    float jitter = frac(52.9829189 * frac(dot(input.pos.xy, float2(0.06711056, 0.00583715))));
    // 抖动给足（0.7）：太小会出摩尔纹/年轮状条带，太大又会显网点，0.7 是折中
    float3 p = ro + dir * (t0 + dt * (0.5 + (jitter - 0.5) * 0.70));

    float trans = 1.0;
    float3 scat = 0.0;
    float thickAbove = -1.0;             // 进入云时测一次头顶厚度
    float3 sunDir = normalize(gSunDir.xyz);
    float mu = dot(dir, sunDir);
    float ph = 0.55 + 2.6 * pow(saturate(mu), 8.0);

    [loop] for (int s = 0; s < steps; s++) {
        float hh;
        float d = cloudDensity(p, hh);
        if (d > 0.008) {
            if (thickAbove < 0.0) {
                // ★ 云底阴影按"云层厚度"算：从进入点垂直向云顶积分
                //   云越厚 → 阳光越透不下来 → 云底越黑
                float dy = (gMisc2.w - p.y) / 3.0;
                float th = 0.0;
                [unroll] for (int k = 0; k < 3; k++)
                    th += cloudDensityCheap(p + float3(0.0, dy * ((float)k + 0.5), 0.0)) * dy;
                thickAbove = th;
            }
            float baseShade = exp(-max(thickAbove, 0.0) * 0.030);

            float lt = cloudLight(p, sunDir);
            float depthK = lt * lt;
            float3 amb = lerp(gAmbientGround.rgb, gAmbientSky.rgb, hh) * 1.05;
            // 云底别太黑：底子抬到 0.65，厚度阴影只压剩下那部分
            float3 lum = amb * (0.65 + 1.00 * depthK) * (0.72 + 0.28 * baseShade)
                       + gSunIrradiance.rgb * ph * depthK * (0.45 + 0.55 * baseShade) * 0.45;

            float aStep = 1.0 - exp(-gMisc.z * d * dt);
            scat += trans * lum * aStep;
            trans *= exp(-gMisc.z * d * dt);
            if (trans < 0.03) break;
        }
        p += dir * dt;
    }

    float alpha = 1.0 - trans;
    float farFade = saturate(1.0 - (t0 - 1200.0) / 700.0);
    farFade *= farFade;
    alpha *= farFade;
    // ★ 阈值抬高：薄薄一层雾（alpha 很小时）直接丢掉。
    //   掠射光线路径特别长，密度再低也能把整片天糊成一层膜
    if (alpha < 0.045) return float4(0.0, 0.0, 0.0, 0.0);
    return float4(scat / max(alpha, 1e-4), alpha);
}
)";

// ============================================================
// Section 10. 初始化 D3D
// ============================================================
static bool initTextures(HINSTANCE hInst) {
    struct TexRes { int id; const char* name; };
    static const TexRes resList[TEX_COUNT] = {
        {IDR_STONE,         "stone"},
        {IDR_DEEPSLATE,     "shenbanstone"},
        {IDR_DIRT,          "nitu"},
        {IDR_SAND,          "shazi"},
        {IDR_GRASS_TOP,     "caoshang"},
        {IDR_LOG_TOP,       "mutoushang"},
        {IDR_LOG_SIDE,      "mutouce"},
        {IDR_TUFF,          "tuff"},
        {IDR_CALCITE,       "calcite"},
        {IDR_ANDESITE,      "andesite"},
        {IDR_DIORITE,       "diorite"},
        {IDR_GRANITE,       "granite"},
        {IDR_PODZOL_TOP,    "podzol_top"},
        {IDR_PODZOL_SIDE,   "podzol_side"},
        {IDR_MYCELIUM,      "mycelium"},
        {IDR_MUD,           "mud"},
        {IDR_RED_SAND,      "red_sand"},
        {IDR_GRAVEL,        "gravel"},
        {IDR_CLAY,          "clay"},
        {IDR_SANDSTONE,     "sandstone"},
        {IDR_RED_SANDSTONE, "red_sandstone"},
        {IDR_TERRACOTTA,    "terracotta"},
        {IDR_PLANKS,        "planks"},
        {IDR_COAL_ORE,      "coal_ore"},
        {IDR_IRON_ORE,      "iron_ore"},
        {IDR_COPPER_ORE,    "copper_ore"},
        {IDR_GOLD_ORE,      "gold_ore"},
        {IDR_REDSTONE_ORE,  "redstone_ore"},
        {IDR_LAPIS_ORE,     "lapis_ore"},
        {IDR_DIAMOND_ORE,   "diamond_ore"},
        {IDR_EMERALD_ORE,   "emerald_ore"},
    };

    ComPtr<IWICImagingFactory> wic;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(wic.GetAddressOf()));
    if (FAILED(hr)) { printf("[TEX] WIC factory failed 0x%08X\n", (unsigned)hr); return false; }

    int texW = 0, texH = 0;
    vector<vector<uint8_t>> texData(TEX_COUNT);

    for (int i = 0; i < TEX_COUNT; i++) {
        HRSRC hrSrc = FindResourceW(hInst, MAKEINTRESOURCEW(resList[i].id), RT_RCDATA);
        if (!hrSrc) { printf("[TEX] FindResource failed: %s\n", resList[i].name); return false; }
        HGLOBAL hg = LoadResource(hInst, hrSrc);
        void* data = LockResource(hg);
        DWORD size = SizeofResource(hInst, hrSrc);
        if (!data || !size) { printf("[TEX] LoadResource failed: %s\n", resList[i].name); return false; }

        ComPtr<IWICStream> stream;
        wic->CreateStream(stream.GetAddressOf());
        stream->InitializeFromMemory((BYTE*)data, size);

        ComPtr<IWICBitmapDecoder> dec;
        wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
                                     dec.GetAddressOf());
        ComPtr<IWICBitmapFrameDecode> frame;
        dec->GetFrame(0, frame.GetAddressOf());

        UINT w = 0, h = 0;
        frame->GetSize(&w, &h);
        if (texW == 0) { texW = (int)w; texH = (int)h; }
        if ((int)w != texW || (int)h != texH) {
            printf("[TEX] Size mismatch for %s (%ux%u, expected %dx%d)\n",
                   resList[i].name, w, h, texW, texH);
            return false;
        }

        ComPtr<IWICFormatConverter> conv;
        wic->CreateFormatConverter(conv.GetAddressOf());
        conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                         WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);

        texData[i].resize((size_t)w * h * 4);
        conv->CopyPixels(nullptr, w * 4, (UINT)texData[i].size(), texData[i].data());
        printf("[TEX] Loaded %-12s %ux%u\n", resList[i].name, w, h);
    }

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = texW;
    desc.Height = texH;
    desc.MipLevels = 1;
    desc.ArraySize = TEX_COUNT;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    vector<D3D11_SUBRESOURCE_DATA> initData(TEX_COUNT);
    for (int i = 0; i < TEX_COUNT; i++) {
        initData[i].pSysMem = texData[i].data();
        initData[i].SysMemPitch = (UINT)(texW * 4);
        initData[i].SysMemSlicePitch = 0;
    }

    HRESULT hrc = g_device->CreateTexture2D(&desc, initData.data(), g_texArray.GetAddressOf());
    if (FAILED(hrc)) { printf("[TEX] CreateTexture2D failed 0x%08X\n", (unsigned)hrc); return false; }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    srvDesc.Texture2DArray.MostDetailedMip = 0;
    srvDesc.Texture2DArray.MipLevels = 1;
    srvDesc.Texture2DArray.FirstArraySlice = 0;
    srvDesc.Texture2DArray.ArraySize = TEX_COUNT;
    hrc = g_device->CreateShaderResourceView(g_texArray.Get(), &srvDesc, g_texArraySRV.GetAddressOf());
    if (FAILED(hrc)) { printf("[TEX] CreateSRV failed 0x%08X\n", (unsigned)hrc); return false; }

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    hrc = g_device->CreateSamplerState(&sd, g_sampler.GetAddressOf());
    if (FAILED(hrc)) { printf("[TEX] CreateSampler failed 0x%08X\n", (unsigned)hrc); return false; }

    printf("[TEX] Texture2DArray created (%d layers, %dx%d)\n", TEX_COUNT, texW, texH);
    return true;
}

static bool initD3D(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = g_width;
    scd.BufferDesc.Height = g_height;
    scd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 };
    D3D_FEATURE_LEVEL obtained;

    ID3D11Device* devRaw = nullptr;
    ID3D11DeviceContext* ctxRaw = nullptr;
    IDXGISwapChain* scRaw = nullptr;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        levels, 2, D3D11_SDK_VERSION,
        &scd, &scRaw, &devRaw, &obtained, &ctxRaw);
    if (FAILED(hr)) {
        printf("[ERR] D3D11CreateDeviceAndSwapChain: 0x%08X\n", (unsigned)hr);
        return false;
    }
    g_device.Attach(devRaw);
    g_context.Attach(ctxRaw);
    g_swapChain.Attach(scRaw);

    ComPtr<ID3D11Texture2D> backBuffer;
    g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)backBuffer.GetAddressOf());
    g_device->CreateRenderTargetView(backBuffer.Get(), nullptr, g_rtv.GetAddressOf());

    bool factoryOK = SUCCEEDED(D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED, g_d2dFactory.GetAddressOf()));
    bool dwriteOK = SUCCEEDED(DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        (IUnknown**)g_dwFactory.GetAddressOf()));
    printf("[HUD] D2D factory: %s  DWrite: %s\n",
           factoryOK ? "OK" : "FAIL", dwriteOK ? "OK" : "FAIL");

    if (factoryOK && dwriteOK) {
        HRESULT hrt = g_dwFactory->CreateTextFormat(
            L"Consolas", nullptr,
            DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, 20.0f, L"en-us",
            g_textFormat.GetAddressOf());
        if (FAILED(hrt)) {
            hrt = g_dwFactory->CreateTextFormat(
                L"Arial", nullptr,
                DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL, 20.0f, L"en-us",
                g_textFormat.GetAddressOf());
        }
        if (SUCCEEDED(hrt) && g_textFormat) {
            g_dwFactory->CreateTextFormat(
                L"Microsoft YaHei", nullptr,
                DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL, 24.0f, L"zh-cn",
                g_textFormatBottom.GetAddressOf());
            if (g_textFormatBottom) {
                g_textFormatBottom->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                g_textFormatBottom->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            }

            ComPtr<IDXGISurface> surface;
            backBuffer->QueryInterface(__uuidof(IDXGISurface), (void**)surface.GetAddressOf());
            if (surface) {
                D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
                    D2D1_RENDER_TARGET_TYPE_DEFAULT,
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
                ComPtr<ID2D1RenderTarget> testRT;
                HRESULT hr2 = g_d2dFactory->CreateDxgiSurfaceRenderTarget(
                    surface.Get(), &props, testRT.GetAddressOf());
                if (SUCCEEDED(hr2) && testRT) {
                    g_d2dAvailable = true;
                } else {
                    printf("[HUD] D2D RT probe failed: 0x%08X\n", (unsigned)hr2);
                }
            }
        }
    }
    printf("[HUD] D2D available: %s\n", g_d2dAvailable ? "YES" : "NO");

    D3D11_TEXTURE2D_DESC dtd = {};
    dtd.Width = g_width; dtd.Height = g_height;
    dtd.MipLevels = 1; dtd.ArraySize = 1;
    dtd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dtd.SampleDesc.Count = 1;
    dtd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    g_device->CreateTexture2D(&dtd, nullptr, g_depthTex.GetAddressOf());
    g_device->CreateDepthStencilView(g_depthTex.Get(), nullptr, g_dsv.GetAddressOf());

    D3D11_VIEWPORT vp = {};
    vp.Width = (float)g_width; vp.Height = (float)g_height;
    vp.MinDepth = 0; vp.MaxDepth = 1;
    g_context->RSSetViewports(1, &vp);

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_BACK;
    rd.DepthClipEnable = TRUE;
    g_device->CreateRasterizerState(&rd, g_rasterState.GetAddressOf());

    D3D11_DEPTH_STENCIL_DESC dsd = {};
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D11_COMPARISON_LESS;
    g_device->CreateDepthStencilState(&dsd, g_dssOpaque.GetAddressOf());
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    g_device->CreateDepthStencilState(&dsd, g_dssTrans.GetAddressOf());

    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    g_device->CreateBlendState(&bd, g_blendState.GetAddressOf());

    ID3DBlob* vsBlob = nullptr; ID3DBlob* psBlob = nullptr;
    ID3DBlob* psTransBlob = nullptr; ID3DBlob* err = nullptr;

    auto compile = [&](int resId, const char* entry, const char* target, ID3DBlob** out) {
        *out = getShaderBlob(resId, g_shaderSource, entry, target);
        if (!*out) {
            printf("[ERR] shader %s unavailable\n", entry);
            return false;
        }
    // ===== 初始化后处理管线 =====
    D3D11_TEXTURE2D_DESC offDesc = {};
    offDesc.Width = g_width;
    offDesc.Height = g_height;
    offDesc.MipLevels = 1;
    offDesc.ArraySize = 1;
    offDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; // HDR 格式
    offDesc.SampleDesc.Count = 1;
    offDesc.Usage = D3D11_USAGE_DEFAULT;
    offDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    g_device->CreateTexture2D(&offDesc, nullptr, g_offscreenTex.GetAddressOf());
    g_device->CreateRenderTargetView(g_offscreenTex.Get(), nullptr, g_offscreenRTV.GetAddressOf());
    g_device->CreateShaderResourceView(g_offscreenTex.Get(), nullptr, g_offscreenSRV.GetAddressOf());

    D3D11_TEXTURE2D_DESC depthDesc = {};
    depthDesc.Width = g_width;
    depthDesc.Height = g_height;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;   // 要做 SRV 必须用无类型格式
    depthDesc.SampleDesc.Count = 1;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hrTex = g_device->CreateTexture2D(&depthDesc, nullptr, g_offscreenDepthTex.GetAddressOf());

    D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
    dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    HRESULT hrDsv = g_device->CreateDepthStencilView(g_offscreenDepthTex.Get(), &dsvDesc, g_offscreenDSV.GetAddressOf());

    // 深度 SRV：云 pass 要用它做遮挡裁剪
    D3D11_SHADER_RESOURCE_VIEW_DESC dsvd = {};
    dsvd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    dsvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    dsvd.Texture2D.MipLevels = 1;
    g_device->CreateShaderResourceView(g_offscreenDepthTex.Get(), &dsvd, g_offscreenDepthSRV.GetAddressOf());
    printf("[DEPTH] tex=0x%08X dsv=0x%08X srv=%p\n", (unsigned)hrTex, (unsigned)hrDsv,
           (void*)g_offscreenDepthSRV.Get());
    fflush(stdout);

    // 全屏着色器（预编译优先）
    ID3DBlob* fsVSB = getShaderBlob(IDR_SHADER_VS_FULL, g_fullscreenShaderSource, "VSFullscreen", "vs_5_0");
    ID3DBlob* fsPSB = getShaderBlob(IDR_SHADER_PS_FULL, g_fullscreenShaderSource, "PSFullscreen", "ps_5_0");
    if (fsVSB) g_device->CreateVertexShader(fsVSB->GetBufferPointer(), fsVSB->GetBufferSize(), nullptr, g_fsVS.GetAddressOf());
    if (fsPSB) g_device->CreatePixelShader(fsPSB->GetBufferPointer(), fsPSB->GetBufferSize(), nullptr, g_fsPS.GetAddressOf());
    if (fsVSB) fsVSB->Release();
    if (fsPSB) fsPSB->Release();

    // 创建采样器
    D3D11_SAMPLER_DESC samDesc = {};
    samDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    g_device->CreateSamplerState(&samDesc, g_fsSampler.GetAddressOf());
    // ===================================
        return true;
    };

    if (!compile(IDR_SHADER_VS_MAIN,  "VSMain",  "vs_5_0", &vsBlob)) return false;
    if (!compile(IDR_SHADER_PS_MAIN,  "PSMain",  "ps_5_0", &psBlob)) return false;
    if (!compile(IDR_SHADER_PS_TRANS, "PSTrans", "ps_5_0", &psTransBlob)) return false;

    g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(),
                                  nullptr, g_vs.GetAddressOf());
    g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(),
                                 nullptr, g_ps.GetAddressOf());
    g_device->CreatePixelShader(psTransBlob->GetBufferPointer(), psTransBlob->GetBufferSize(),
                                 nullptr, g_psTrans.GetAddressOf());

    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXLAYER", 0, DXGI_FORMAT_R32_FLOAT,       0, 44, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "SHADE",    0, DXGI_FORMAT_R32_FLOAT,       0, 48, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "LIGHT",    0, DXGI_FORMAT_R32_FLOAT,       0, 52, D3D11_INPUT_PER_VERTEX_DATA, 0 }, // ★ 新增
    };
    g_device->CreateInputLayout(layout, 7, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), g_inputLayout.GetAddressOf());

    vsBlob->Release(); psBlob->Release(); psTransBlob->Release();

    D3D11_BUFFER_DESC cbd = {};
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.ByteWidth = sizeof(PerFrameCB);
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    g_device->CreateBuffer(&cbd, nullptr, g_cbuffer.GetAddressOf());

    // ================= ★ 阴影贴图 / 太阳常量缓冲 / 天空着色器 =================
    {
        D3D11_TEXTURE2D_DESC sd = {};
        sd.Width = SHADOW_SIZE; sd.Height = SHADOW_SIZE;
        sd.MipLevels = 1; sd.ArraySize = 1;
        sd.Format = DXGI_FORMAT_R32_TYPELESS;
        sd.SampleDesc.Count = 1;
        sd.Usage = D3D11_USAGE_DEFAULT;
        sd.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        g_device->CreateTexture2D(&sd, nullptr, g_shadowTex.GetAddressOf());

        D3D11_DEPTH_STENCIL_VIEW_DESC dsvd = {};
        dsvd.Format = DXGI_FORMAT_D32_FLOAT;
        dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        g_device->CreateDepthStencilView(g_shadowTex.Get(), &dsvd, g_shadowDSV.GetAddressOf());

        D3D11_SHADER_RESOURCE_VIEW_DESC srvd = {};
        srvd.Format = DXGI_FORMAT_R32_FLOAT;
        srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MipLevels = 1;
        g_device->CreateShaderResourceView(g_shadowTex.Get(), &srvd, g_shadowSRV.GetAddressOf());

        D3D11_SAMPLER_DESC sdesc = {};
        sdesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        sdesc.AddressU = sdesc.AddressV = sdesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sdesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
        sdesc.MaxLOD = D3D11_FLOAT32_MAX;
        g_device->CreateSamplerState(&sdesc, g_shadowSampler.GetAddressOf());

        D3D11_BUFFER_DESC sbd = {};
        sbd.Usage = D3D11_USAGE_DYNAMIC;
        sbd.ByteWidth = sizeof(SunCB);
        sbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        sbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        g_device->CreateBuffer(&sbd, nullptr, g_sunCB.GetAddressOf());

        ID3DBlob* skyVSB = getShaderBlob(IDR_SHADER_VS_SKY, g_shaderSource, "VSSky", "vs_5_0");
        ID3DBlob* skyPSB = getShaderBlob(IDR_SHADER_PS_SKY, g_shaderSource, "PSSky", "ps_5_0");
        if (skyVSB) g_device->CreateVertexShader(skyVSB->GetBufferPointer(), skyVSB->GetBufferSize(),
                                                 nullptr, g_skyVS.GetAddressOf());
        if (skyPSB) g_device->CreatePixelShader(skyPSB->GetBufferPointer(), skyPSB->GetBufferSize(),
                                                nullptr, g_skyPS.GetAddressOf());
        if (skyVSB) skyVSB->Release();
        if (skyPSB) skyPSB->Release();

        // ---- 半分辨率云 RT + 云 / 合成 着色器 ----
        D3D11_TEXTURE2D_DESC cld = {};
        cld.Width  = (UINT)max(1, g_width / 2);
        cld.Height = (UINT)max(1, g_height / 2);
        cld.MipLevels = 1; cld.ArraySize = 1;
        cld.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        cld.SampleDesc.Count = 1;
        cld.Usage = D3D11_USAGE_DEFAULT;
        cld.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        g_device->CreateTexture2D(&cld, nullptr, g_cloudTex.GetAddressOf());
        g_device->CreateRenderTargetView(g_cloudTex.Get(), nullptr, g_cloudRTV.GetAddressOf());
        g_device->CreateShaderResourceView(g_cloudTex.Get(), nullptr, g_cloudSRV.GetAddressOf());

        ID3DBlob* clB = getShaderBlob(IDR_SHADER_PS_CLOUD, g_shaderSource, "PSCloud", "ps_5_0");
        if (clB) {
            g_device->CreatePixelShader(clB->GetBufferPointer(), clB->GetBufferSize(),
                                        nullptr, g_cloudPS.GetAddressOf());
            clB->Release();
        }

        ID3DBlob* ccB = getShaderBlob(IDR_SHADER_PS_COMP, g_fullscreenShaderSource, "PSCloudComposite", "ps_5_0");
        if (ccB) {
            g_device->CreatePixelShader(ccB->GetBufferPointer(), ccB->GetBufferSize(),
                                        nullptr, g_compPS.GetAddressOf());
            ccB->Release();
        }

        // ---- 云影图（俯视光学厚度，160x160） ----
        D3D11_TEXTURE2D_DESC csd = {};
        csd.Width = CS_SIZE; csd.Height = CS_SIZE;
        csd.MipLevels = 1; csd.ArraySize = 1;
        csd.Format = DXGI_FORMAT_R16_FLOAT;
        csd.SampleDesc.Count = 1;
        csd.Usage = D3D11_USAGE_DEFAULT;
        csd.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        g_device->CreateTexture2D(&csd, nullptr, g_csTex.GetAddressOf());
        g_device->CreateRenderTargetView(g_csTex.Get(), nullptr, g_csRTV.GetAddressOf());
        g_device->CreateShaderResourceView(g_csTex.Get(), nullptr, g_csSRV.GetAddressOf());

        ID3DBlob* csB = getShaderBlob(IDR_SHADER_PS_CLOUDSHADOW, g_shaderSource, "PSCloudShadow", "ps_5_0");
        if (csB) {
            g_device->CreatePixelShader(csB->GetBufferPointer(), csB->GetBufferSize(),
                                        nullptr, g_csPS.GetAddressOf());
            csB->Release();
        }
    }

    // ★ 创建粒子资源
    {
        D3D11_BUFFER_DESC vbDesc = {};
        vbDesc.Usage = D3D11_USAGE_DYNAMIC;
        vbDesc.ByteWidth = MAX_PARTICLES * 4 * sizeof(ParticleVertex);
        vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        g_device->CreateBuffer(&vbDesc, nullptr, g_particleVB.GetAddressOf());

        std::vector<uint32_t> idx(MAX_PARTICLES * 6);
        for (int i = 0; i < MAX_PARTICLES; i++) {
            idx[i*6 + 0] = i*4 + 0;
            idx[i*6 + 1] = i*4 + 1;
            idx[i*6 + 2] = i*4 + 2;
            idx[i*6 + 3] = i*4 + 0;
            idx[i*6 + 4] = i*4 + 2;
            idx[i*6 + 5] = i*4 + 3;
        }
        D3D11_BUFFER_DESC ibDesc = {};
        ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
        ibDesc.ByteWidth = (UINT)(idx.size() * sizeof(uint32_t));
        ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA ibData = {};
        ibData.pSysMem = idx.data();
        g_device->CreateBuffer(&ibDesc, &ibData, g_particleIB.GetAddressOf());

        ID3DBlob* pvsBlob = getShaderBlob(IDR_SHADER_VS_PARTICLE, g_particleShaderSource, "VSParticle", "vs_5_0");
        ID3DBlob* ppsBlob = getShaderBlob(IDR_SHADER_PS_PARTICLE, g_particleShaderSource, "PSParticle", "ps_5_0");
        if (!pvsBlob || !ppsBlob) {
            printf("[ERR] particle shader unavailable\n");
            return false;
        }

        g_device->CreateVertexShader(pvsBlob->GetBufferPointer(), pvsBlob->GetBufferSize(),
                                     nullptr, g_particleVS.GetAddressOf());
        g_device->CreatePixelShader(ppsBlob->GetBufferPointer(), ppsBlob->GetBufferSize(),
                                    nullptr, g_particlePS.GetAddressOf());

        D3D11_INPUT_ELEMENT_DESC pLayout[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "SIZE",     0, DXGI_FORMAT_R32_FLOAT,       0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "CORNER",   0, DXGI_FORMAT_R32G32_FLOAT,    0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "COLOR",    0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "ALPHA",    0, DXGI_FORMAT_R32_FLOAT,       0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        };
        g_device->CreateInputLayout(pLayout, 5, pvsBlob->GetBufferPointer(),
                                    pvsBlob->GetBufferSize(),
                                    g_particleLayout.GetAddressOf());
        pvsBlob->Release(); ppsBlob->Release();

        D3D11_RASTERIZER_DESC rd2 = {};
        rd2.FillMode = D3D11_FILL_SOLID;
        rd2.CullMode = D3D11_CULL_NONE;
        rd2.DepthClipEnable = TRUE;
        g_device->CreateRasterizerState(&rd2, g_rasterNoCull.GetAddressOf());

        printf("[FX] Particle system ready (%d capacity)\n", MAX_PARTICLES);
    }

    if (!initTextures(GetModuleHandle(nullptr))) {
        printf("[TEX] initTextures failed\n");
        return false;
    }
    return true;
}

// ============================================================
// Section 11. 流式管理
// ============================================================
static int g_lastPlayerCx = INT_MIN;
static int g_lastPlayerCz = INT_MIN;

static void flushDirtyChunk(int cx, int cz) {
    shared_ptr<G::ChunkData> cd;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        auto it = G::chunks.find(chunkKey(cx, cz));
        if (it == G::chunks.end()) return;
        cd = it->second;
        if (!cd->dirty) return;
    }
    Save::g_store.writeChunk(cx, cz, *cd);
    cd->dirty = false;
}

static void unloadChunk(int cx, int cz) {
    flushDirtyChunk(cx, cz);
    releaseChunkMesh(cx, cz);
    {
        lock_guard<mutex> lk(g_rebuildMutex);
        g_meshesToRebuild.erase(chunkKey(cx, cz));
    }
    lock_guard<mutex> lk(G::chunksMutex);
    G::chunks.erase(chunkKey(cx, cz));
}

static bool loadOrGenerateChunk(int cx, int cz) {
    uint64_t key = chunkKey(cx, cz);
    {
        lock_guard<mutex> lk(G::chunksMutex);
        if (G::chunks.count(key)) return false;
    }
    auto cd = make_shared<G::ChunkData>();
    bool fromDisk = Save::g_store.readChunk(cx, cz, *cd);
    if (!fromDisk) {
        generateChunkData(*cd, cx, cz);   // 内部已调 CalculateLightBFS
        Save::g_store.writeChunk(cx, cz, *cd);
    } else {
        CalculateLightBFS(*cd, cx, cz);   // ★ 光照不进存档，读档后必须重算
    }
    {
        lock_guard<mutex> lk(G::chunksMutex);
        G::chunks[key] = cd;
    }
    return true;
}

static void streamingUpdate() {
    int pcx = toChunk((int)floorf(G::camPos.x));
    int pcz = toChunk((int)floorf(G::camPos.z));

    bool moved = (pcx != g_lastPlayerCx || pcz != g_lastPlayerCz);
    g_lastPlayerCx = pcx;
    g_lastPlayerCz = pcz;

    if (moved) {
        vector<uint64_t> toUnload;
        {
            lock_guard<mutex> lk(G::chunksMutex);
            for (auto& kv : G::chunks) {
                int cx = (int)(kv.first >> 32);
                int cz = (int)(kv.first & 0xFFFFFFFF);
                if (abs(cx - pcx) > g_unloadRadius || abs(cz - pcz) > g_unloadRadius)
                    toUnload.push_back(kv.first);
            }
        }
        for (uint64_t k : toUnload) {
            int cx = (int)(k >> 32);
            int cz = (int)(k & 0xFFFFFFFF);
            unloadChunk(cx, cz);
        }
    }

    size_t loadedSoFar;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        loadedSoFar = G::chunks.size();
    }
    int budget = (loadedSoFar < STARTUP_FAST_LOAD_UNTIL)
                 ? LOAD_BUDGET_FAST
                 : LOAD_BUDGET_PER_FRAME;

    struct Job { int cx, cz, d2; };
    vector<Job> jobs;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        for (int dz = -g_loadRadius; dz <= g_loadRadius; dz++) {
            for (int dx = -g_loadRadius; dx <= g_loadRadius; dx++) {
                int cx = pcx + dx, cz = pcz + dz;
                if (G::chunks.count(chunkKey(cx, cz))) continue;
                jobs.push_back({cx, cz, dx*dx + dz*dz});
            }
        }
    }
    sort(jobs.begin(), jobs.end(),
         [](const Job& a, const Job& b){ return a.d2 < b.d2; });

    for (auto& j : jobs) {
        if (budget-- <= 0) break;
        if (loadOrGenerateChunk(j.cx, j.cz)) {
            for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dz == 0) continue;
                markMeshDirty(j.cx + dx, j.cz + dz);
            }
            markMeshDirty(j.cx, j.cz);
        }
    }

    vector<pair<int,int>> needMesh;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        for (auto& kv : G::chunks) {
            if ((int)needMesh.size() >= 4) break;
            int cx = (int)(kv.first >> 32);
            int cz = (int)(kv.first & 0xFFFFFFFF);
            if (abs(cx - pcx) > g_loadRadius || abs(cz - pcz) > g_loadRadius) continue;
            bool haveMesh;
            {
                lock_guard<mutex> lk2(g_meshMutex);
                haveMesh = g_activeMeshes.count(kv.first) != 0;
            }
            if (!haveMesh) needMesh.push_back({cx, cz});
        }
    }
    for (auto& p : needMesh) {
        if (!rebuildChunkMesh(p.first, p.second)) {
            markMeshDirty(p.first, p.second);
        }
    }

    vector<uint64_t> toRebuild;
    {
        lock_guard<mutex> lk(g_rebuildMutex);
        int n = 0;
        for (auto it = g_meshesToRebuild.begin();
             it != g_meshesToRebuild.end() && n < MAX_MESH_REBUILD_PER_FRAME; ) {
            toRebuild.push_back(*it);
            it = g_meshesToRebuild.erase(it);
            n++;
        }
    }
    for (uint64_t k : toRebuild) {
        int cx = (int)(k >> 32);
        int cz = (int)(k & 0xFFFFFFFF);
        bool exists;
        {
            lock_guard<mutex> lk(G::chunksMutex);
            exists = G::chunks.count(k) != 0;
        }
        if (!exists) continue;
        if (!rebuildChunkMesh(cx, cz)) {
            markMeshDirty(cx, cz);
        }
    }
}

static void flushAllDirty() {
    vector<uint64_t> keys;
    {
        lock_guard<mutex> lk(G::chunksMutex);
        for (auto& kv : G::chunks) {
            if (kv.second->dirty) keys.push_back(kv.first);
        }
    }
    for (uint64_t k : keys) {
        int cx = (int)(k >> 32);
        int cz = (int)(k & 0xFFFFFFFF);
        flushDirtyChunk(cx, cz);
    }
}

// ============================================================
// Section 11.5. 粒子系统
// ============================================================
struct Particle {
    XMFLOAT3 pos;
    XMFLOAT3 vel;
    XMFLOAT3 color;
    float    life;
    float    maxLife;
    float    size;
    bool     active;
};

static Particle g_particles[MAX_PARTICLES] = {};
static int      g_particleCursor = 0;

static void spawnParticle(const XMFLOAT3& pos, const XMFLOAT3& vel,
                          const XMFLOAT3& color, float life, float size) {
    Particle& p = g_particles[g_particleCursor];
    g_particleCursor = (g_particleCursor + 1) % MAX_PARTICLES;
    p.pos = pos;
    p.vel = vel;
    p.color = color;
    p.life = life;
    p.maxLife = life;
    p.size = size;
    p.active = true;
}

static void spawnBlockBreakParticles(int wx, int wy, int wz, Block b) {
    if (b == Block::AIR) return;
    const BlockInfo& bi = g_blockInfo[(int)b];
    float cr = bi.r / 255.0f;
    float cg = bi.g / 255.0f;
    float cb = bi.b / 255.0f;

    uint64_t s = (uint64_t)(wx * 73856093) ^ (uint64_t)(wy * 19349663) ^ (uint64_t)(wz * 83492791);
    Rng rng(s);

    for (int i = 0; i < PARTICLES_PER_BREAK; i++) {
        XMFLOAT3 pos(
            wx + 0.15f + rng.f01() * 0.7f,
            wy + 0.15f + rng.f01() * 0.7f,
            wz + 0.15f + rng.f01() * 0.7f);

        XMFLOAT3 vel(
            (rng.f01() - 0.5f) * 5.0f,
            3.0f + rng.f01() * 3.0f,
            (rng.f01() - 0.5f) * 5.0f);

        float tint = 0.75f + rng.f01() * 0.5f;
        XMFLOAT3 col(cr * tint, cg * tint, cb * tint);

        float life = 0.8f + rng.f01() * 0.6f;
        float size = 0.10f + rng.f01() * 0.06f;

        spawnParticle(pos, vel, col, life, size);
    }
}

static void updateParticles(float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle& p = g_particles[i];
        if (!p.active) continue;

        p.vel.y -= PARTICLE_GRAVITY * dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.pos.z += p.vel.z * dt;

        p.life -= dt;
        if (p.life <= 0.0f) p.active = false;
    }
}

// ============================================================
// Section 12. 物理 & 射线
// ============================================================
static bool collideAABB(const XMFLOAT3& pos) {
    float minX = pos.x - PLAYER_HALF_W;
    float maxX = pos.x + PLAYER_HALF_W;
    float minY = pos.y;
    float maxY = pos.y + PLAYER_HEIGHT;
    float minZ = pos.z - PLAYER_HALF_W;
    float maxZ = pos.z + PLAYER_HALF_W;

    int x0 = (int)floorf(minX);
    int x1 = (int)floorf(maxX - 1e-4f);
    int y0 = (int)floorf(minY);
    int y1 = (int)floorf(maxY - 1e-4f);
    int z0 = (int)floorf(minZ);
    int z1 = (int)floorf(maxZ - 1e-4f);

    for (int y = y0; y <= y1; y++)
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++)
                if (isSolidBlock(getBlock(x, y, z)))
                    return true;
    return false;
}

static bool blockIntersectsPlayer(float bx, float by, float bz) {
    float pminX = G::camPos.x - PLAYER_HALF_W;
    float pmaxX = G::camPos.x + PLAYER_HALF_W;
    float pminY = G::camPos.y;
    float pmaxY = G::camPos.y + PLAYER_HEIGHT;
    float pminZ = G::camPos.z - PLAYER_HALF_W;
    float pmaxZ = G::camPos.z + PLAYER_HALF_W;

    return (pminX < bx + 1 && pmaxX > bx &&
            pminY < by + 1 && pmaxY > by &&
            pminZ < bz + 1 && pmaxZ > bz);
}

static void updateFlyCamera(float dt) {
    float speed = FLY_SPEED * dt;
    XMFLOAT3 fwd(sinf(G::yaw)*cosf(G::pitch), sinf(G::pitch), cosf(G::yaw)*cosf(G::pitch));
    XMFLOAT3 right(cosf(G::yaw), 0, -sinf(G::yaw));

    if (G::keys['W']) { G::camPos.x += fwd.x*speed; G::camPos.y += fwd.y*speed; G::camPos.z += fwd.z*speed; }
    if (G::keys['S']) { G::camPos.x -= fwd.x*speed; G::camPos.y -= fwd.y*speed; G::camPos.z -= fwd.z*speed; }
    if (G::keys['A']) { G::camPos.x -= right.x*speed; G::camPos.z -= right.z*speed; }
    if (G::keys['D']) { G::camPos.x += right.x*speed; G::camPos.z += right.z*speed; }
    if (G::keys['Q']) G::camPos.y -= speed;
    if (G::keys['E']) G::camPos.y += speed;

    G::playerVel = XMFLOAT3(0,0,0);
    G::onGround = false;
    G::inWater = false;
}

static void updateSurvivalCamera(float dt) {
    int fx = (int)floorf(G::camPos.x);
    int fy = (int)floorf(G::camPos.y + 0.1f);
    int fz = (int)floorf(G::camPos.z);
    Block feetBlock = getBlock(fx, fy, fz);
    G::inWater = (feetBlock == Block::WATER);

    float sy = sinf(G::yaw), cy = cosf(G::yaw);
    float fwdX = sy, fwdZ = cy;
    float rightX = cy, rightZ = -sy;

    float mvX = 0, mvZ = 0;
    if (G::keys['W']) { mvX += fwdX; mvZ += fwdZ; }
    if (G::keys['S']) { mvX -= fwdX; mvZ -= fwdZ; }
    if (G::keys['A']) { mvX -= rightX; mvZ -= rightZ; }
    if (G::keys['D']) { mvX += rightX; mvZ += rightZ; }

    bool sprinting = (G::keys[VK_SHIFT] != 0);
    float speed = sprinting ? WALK_SPEED_SPRINT : WALK_SPEED_NORMAL;

    float mvLen = sqrtf(mvX*mvX + mvZ*mvZ);
    if (mvLen > 1e-4f) {
        mvX = mvX / mvLen * speed;
        mvZ = mvZ / mvLen * speed;
    } else {
        mvX = mvZ = 0;
    }

    bool spaceDown = G::keys[VK_SPACE] != 0;

    if (G::inWater) {
        G::onGround = false;
        if (spaceDown) {
            G::playerVel.y = SWIM_UP_SPEED;
        } else {
            G::playerVel.y = SWIM_DOWN_SPEED;
        }
    } else {
        bool overrideY = false;
        float overrideVelY = 0;

        if (G::onGround && spaceDown) {
            overrideY = true;
            overrideVelY = JUMP_VELOCITY;
            G::onGround = false;
        }

        if (overrideY) {
            G::playerVel.y = overrideVelY;
        } else {
            G::playerVel.y -= GRAVITY * dt;
            if (G::playerVel.y < TERMINAL_VELOCITY)
                G::playerVel.y = TERMINAL_VELOCITY;
        }
    }

    const float STEP = 0.2f;

    {
        float dxRemain = mvX * dt;
        while (fabsf(dxRemain) > 1e-6f) {
            float step = dxRemain;
            if (fabsf(step) > STEP) step = (step > 0) ? STEP : -STEP;
            XMFLOAT3 test = G::camPos;
            test.x += step;
            if (collideAABB(test)) { G::playerVel.x = 0; break; }
            G::camPos.x = test.x;
            dxRemain -= step;
        }
    }

    {
        float dzRemain = mvZ * dt;
        while (fabsf(dzRemain) > 1e-6f) {
            float step = dzRemain;
            if (fabsf(step) > STEP) step = (step > 0) ? STEP : -STEP;
            XMFLOAT3 test = G::camPos;
            test.z += step;
            if (collideAABB(test)) { G::playerVel.z = 0; break; }
            G::camPos.z = test.z;
            dzRemain -= step;
        }
    }

    {
        float dyRemain = G::playerVel.y * dt;
        bool hitGroundThisFrame = false;
        while (fabsf(dyRemain) > 1e-6f) {
            float step = dyRemain;
            if (fabsf(step) > STEP) step = (step > 0) ? STEP : -STEP;
            XMFLOAT3 test = G::camPos;
            test.y += step;
            if (collideAABB(test)) {
                if (step < 0) hitGroundThisFrame = true;
                G::playerVel.y = 0;
                break;
            }
            G::camPos.y = test.y;
            dyRemain -= step;
        }
        if (hitGroundThisFrame) G::onGround = true;
    }

    if (G::camPos.y < RY0) {
        G::camPos.y = RY0 + 1;
        G::playerVel.y = 0;
        G::onGround = true;
    }
}

static void switchMode(int newMode) {
    if (newMode == G::playerMode) return;

    if (newMode == 1) {
        G::camPos.y -= PLAYER_EYE_HEIGHT;

        int safety = 0;
        while (collideAABB(G::camPos) && safety++ < 200)
            G::camPos.y += 1.0f;

        G::playerVel = XMFLOAT3(0,0,0);
        G::onGround = false;
        G::inWater = false;
        G::playerMode = 1;
        printf("[MODE] Survival (gravity + collision)\n");
    } else {
        G::camPos.y += PLAYER_EYE_HEIGHT;
        G::playerVel = XMFLOAT3(0,0,0);
        G::onGround = false;
        G::inWater = false;
        G::playerMode = 0;
        printf("[MODE] Spectator (fly)\n");
    }
}

static void updateCamera(float dt) {
    if (G::playerMode == 1) updateSurvivalCamera(dt);
    else                    updateFlyCamera(dt);
}

struct VoxelHit {
    bool  hit = false;
    int   x, y, z;
    int   px, py, pz;
};
static VoxelHit raycastVoxel(const XMFLOAT3& origin, const XMFLOAT3& dir,
                              float maxDist) {
    VoxelHit r;
    int x = (int)floorf(origin.x);
    int y = (int)floorf(origin.y);
    int z = (int)floorf(origin.z);

    int sx = (dir.x > 0) ? 1 : (dir.x < 0 ? -1 : 0);
    int sy = (dir.y > 0) ? 1 : (dir.y < 0 ? -1 : 0);
    int sz = (dir.z > 0) ? 1 : (dir.z < 0 ? -1 : 0);

    const float INF = 1e30f;
    float tMaxX = (sx != 0) ? ((sx > 0 ? (x + 1 - origin.x) : (origin.x - x)) / fabsf(dir.x)) : INF;
    float tMaxY = (sy != 0) ? ((sy > 0 ? (y + 1 - origin.y) : (origin.y - y)) / fabsf(dir.y)) : INF;
    float tMaxZ = (sz != 0) ? ((sz > 0 ? (z + 1 - origin.z) : (origin.z - z)) / fabsf(dir.z)) : INF;
    float tDX = (sx != 0) ? 1.0f / fabsf(dir.x) : INF;
    float tDY = (sy != 0) ? 1.0f / fabsf(dir.y) : INF;
    float tDZ = (sz != 0) ? 1.0f / fabsf(dir.z) : INF;

    int lastX = x, lastY = y, lastZ = z;
    float t = 0.0f;

    while (t <= maxDist) {
        Block b = getBlock(x, y, z);
        if (b != Block::AIR && b != Block::WATER) {
            r.hit = true;
            r.x = x; r.y = y; r.z = z;
            r.px = lastX; r.py = lastY; r.pz = lastZ;
            return r;
        }
        lastX = x; lastY = y; lastZ = z;

        if (tMaxX < tMaxY && tMaxX < tMaxZ) {
            x += sx; t = tMaxX; tMaxX += tDX;
        } else if (tMaxY < tMaxZ) {
            y += sy; t = tMaxY; tMaxY += tDY;
        } else {
            z += sz; t = tMaxZ; tMaxZ += tDZ;
        }
    }
    return r;
}

struct FrustumPlane { XMFLOAT3 n; float d; };
static void extractFrustumPlanes(const XMMATRIX& vp, FrustumPlane planes[6]) {
    XMFLOAT4X4 m; XMStoreFloat4x4(&m, vp);

    planes[0] = {{m._14 + m._11, m._24 + m._21, m._34 + m._31}, m._44 + m._41};
    planes[1] = {{m._14 - m._11, m._24 - m._21, m._34 - m._31}, m._44 - m._41};
    planes[2] = {{m._14 + m._12, m._24 + m._22, m._34 + m._32}, m._44 + m._42};
    planes[3] = {{m._14 - m._12, m._24 - m._22, m._34 - m._32}, m._44 - m._42};
    planes[4] = {{m._13, m._23, m._33}, m._43};
    planes[5] = {{m._14 - m._13, m._24 - m._23, m._34 - m._33}, m._44 - m._43};

    for (int i = 0; i < 6; i++) {
        float len = sqrtf(planes[i].n.x*planes[i].n.x +
                          planes[i].n.y*planes[i].n.y +
                          planes[i].n.z*planes[i].n.z);
        if (len > 0) {
            planes[i].n.x /= len; planes[i].n.y /= len;
            planes[i].n.z /= len; planes[i].d /= len;
        }
    }
}
static bool sphereInFrustum(const FrustumPlane planes[6],
                            const XMFLOAT3& c, float r) {
    for (int i = 0; i < 6; i++) {
        float d = planes[i].n.x * c.x + planes[i].n.y * c.y +
                  planes[i].n.z * c.z + planes[i].d;
        if (d < -r) return false;
    }
    return true;
}

static void execConsoleLine(const std::string& raw) {
    std::string line = raw;
    for (char& c : line) c = (char)tolower((unsigned char)c);   // 大小写不敏感

    if (line.rfind("/time", 0) == 0) {
        float t = 0.0f;
        int got = 0;
        if (sscanf_s(line.c_str(), "/time set %f", &t) == 1) got = 1;
        else if (sscanf_s(line.c_str(), "/time %f", &t) == 1) got = 1;
        if (got) {
            if (t < 0.0f) t = 0.0f;
            if (t > 23.99f) t = 23.99f;
            g_timeOfDay = t;
            char b[96];
            sprintf_s(b, "time set to %.2f h (sun %s)", t, (t >= 6.0f && t < 18.0f) ? "up" : "down");
            g_cmdLog.push_back(b);
        } else {
            char b[160];
            sprintf_s(b, "time = %.2f h  (0=midnight 6=sunrise 12=noon 18=sunset)", g_timeOfDay);
            g_cmdLog.push_back(b);
            g_cmdLog.push_back("usage: /time set <0-24>");
        }
    } else if (line.rfind("/cl mak", 0) == 0) {
        // 用法：/cl mak <a|b|g|x> <拉伸x100> <砧x1000>
        //   /cl mak a 185 010  → α 尺度、拉伸 1.85、砧 0.10（浓积云）
        //   /cl mak b 210 025  → β 尺度、拉伸 2.10、砧 0.25（秃积雨云）
        //   /cl mak x 210 025  → 尺度随机
        char sc[8] = { 0 };
        int iv = 0, ia = 0;
        if (sscanf_s(line.c_str(), "/cl mak %7s %d %d", sc, (unsigned)sizeof(sc), &iv, &ia) == 3) {
            float scaleK;
            char c = sc[0];
            if (c == 'a') scaleK = 1.65f;        // α 中尺度对流系统
            else if (c == 'b') scaleK = 1.15f;   // β 多单体
            else if (c == 'g') scaleK = 0.65f;   // γ 单体积雨云
            else {                                // x = 随机
                uint32_t h = hashU32((uint32_t)(int)(g_renderTimeNow * 997.0f) ^ 0x9E3779B9u);
                scaleK = 0.65f + (float)(h & 0xFFFF) / 65535.0f;
            }
            g_stormScaleK = scaleK;
            g_stormVst    = (float)iv / 100.0f;    // 185 → 1.85
            g_stormAnvil  = (float)ia / 100.0f;    // 010 → 0.10
            g_stormT0     = g_renderTimeNow;
            g_stormOn     = true;
            char b[128];
            sprintf_s(b, "cl mak: scale=%.2f vst=%.2f anvil=%.3f (evolving ~6s)",
                      g_stormScaleK, g_stormVst, g_stormAnvil);
            g_cmdLog.push_back(b);
        } else {
            g_cmdLog.push_back("usage: /cl mak <a|b|g|x> <vst x100> <anvil x1000>");
            g_cmdLog.push_back("ex: /cl mak a 185 010   /cl mak b 210 025");
        }
    } else if (line == "/help" || line.empty()) {
        g_cmdLog.push_back("commands: /time set <0-24>   /cl mak <a|b|g|x> <vst> <anvil>");
    } else {
        g_cmdLog.push_back("unknown: " + raw);
    }
    while (g_cmdLog.size() > 6) g_cmdLog.erase(g_cmdLog.begin());
}

static void drawHudAndCrosshair(float fps) {
    if (!g_d2dAvailable || !g_d2dFactory || !g_textFormat) return;

    ComPtr<ID3D11Texture2D> backBuffer;
    if (FAILED(g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D),
                                      (void**)backBuffer.GetAddressOf()))) return;

    ComPtr<IDXGISurface> dxgiSurface;
    if (FAILED(backBuffer->QueryInterface(__uuidof(IDXGISurface),
                                          (void**)dxgiSurface.GetAddressOf()))) return;

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));

    ComPtr<ID2D1RenderTarget> rt;
    HRESULT hrRT = g_d2dFactory->CreateDxgiSurfaceRenderTarget(
        dxgiSurface.Get(), &props, rt.GetAddressOf());
    if (FAILED(hrRT) || !rt) return;

    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    ComPtr<ID2D1SolidColorBrush> brushText, brushShadow, brushCross;
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.95f), brushText.GetAddressOf());
    rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1.00f), brushShadow.GetAddressOf());
    rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1.00f), brushCross.GetAddressOf());

    rt->BeginDraw();

    {
        int pcx = toChunk((int)floorf(G::camPos.x));
        int pcz = toChunk((int)floorf(G::camPos.z));

        size_t numChunks;
        {
            lock_guard<mutex> lk(G::chunksMutex);
            numChunks = G::chunks.size();
        }

        wchar_t buf[512];
        swprintf_s(buf, 512,
            L"FPS: %.1f\n"
            L"X: %.2f   Y: %.2f   Z: %.2f\n"
            L"Chunk: (%d, %d)\n"
            L"Loaded: %zu\n"
            L"Mode: %s\n"
            L"Time: %.2f h",
            fps,
            G::camPos.x, G::camPos.y, G::camPos.z,
            pcx, pcz, numChunks,
            (G::playerMode == 1) ? L"Survival [M]" : L"Spectator [N]",
            g_timeOfDay);

        const wchar_t* txt = buf;
        UINT32 len = (UINT32)wcslen(txt);

        if (brushShadow) {
            rt->DrawText(txt, len, g_textFormat.Get(),
                D2D1::RectF(11, 11, 511, 211), brushShadow.Get());
            rt->DrawText(txt, len, g_textFormat.Get(),
                D2D1::RectF(13, 13, 513, 213), brushShadow.Get());
        }
        if (brushText) {
            rt->DrawText(txt, len, g_textFormat.Get(),
                D2D1::RectF(12, 12, 512, 212), brushText.Get());
        }
    }

    if (brushCross) {
        float cx = g_width  * 0.5f;
        float cy = g_height * 0.5f;
        const float gap   = 3.0f;
        const float len   = 9.0f;
        const float thick = 1.5f;
        const float half  = thick * 0.5f;

        rt->FillRectangle(
            D2D1::RectF(cx - half, cy - gap - len, cx + half, cy - gap),
            brushCross.Get());
        rt->FillRectangle(
            D2D1::RectF(cx - half, cy + gap, cx + half, cy + gap + len),
            brushCross.Get());
        rt->FillRectangle(
            D2D1::RectF(cx - gap - len, cy - half, cx - gap, cy + half),
            brushCross.Get());
        rt->FillRectangle(
            D2D1::RectF(cx + gap, cy - half, cx + gap + len, cy + half),
            brushCross.Get());
    }

    if (g_textFormatBottom) {
        wchar_t buf[128];
        swprintf_s(buf, 128, L"[%d/%d]  %ls",
                   G::heldBlockIndex + 1, g_selectableCount,
                   blockNameCN(G::heldBlock));

        D2D1_RECT_F rb = D2D1::RectF(
            g_width * 0.5f - 300.0f, g_height - 60.0f,
            g_width * 0.5f + 300.0f, g_height - 16.0f);

        if (brushShadow) {
            D2D1_RECT_F rs1 = D2D1::RectF(rb.left + 1, rb.top + 1, rb.right + 1, rb.bottom + 1);
            D2D1_RECT_F rs2 = D2D1::RectF(rb.left + 2, rb.top + 2, rb.right + 2, rb.bottom + 2);
            rt->DrawText(buf, (UINT32)wcslen(buf), g_textFormatBottom.Get(), rs1, brushShadow.Get());
            rt->DrawText(buf, (UINT32)wcslen(buf), g_textFormatBottom.Get(), rs2, brushShadow.Get());
        }
        if (brushText) {
            rt->DrawText(buf, (UINT32)wcslen(buf), g_textFormatBottom.Get(), rb, brushText.Get());
        }
    }

    // ---- 右上角：控制台说明提示 ----
    if (brushText && !g_helpOpen) {
        const wchar_t* hint = L"alt+ctrl+L  查看使用说明";
        rt->DrawText(hint, (UINT32)wcslen(hint), g_textFormat.Get(),
                     D2D1::RectF((float)g_width - 340.0f, 6.0f, (float)g_width - 10.0f, 38.0f),
                     brushText.Get());
    }

    // ---- 全应用使用说明面板（alt+ctrl+L） ----
    if (g_helpOpen) {
        ComPtr<ID2D1SolidColorBrush> brushHelp;
        rt->CreateSolidColorBrush(D2D1::ColorF(0.02f, 0.03f, 0.05f, 0.92f), brushHelp.GetAddressOf());
        float pw = (float)g_width * 0.92f, ph = (float)g_height - 40.0f;
        if (pw > 1180.0f) pw = 1180.0f;
        if (ph > 660.0f) ph = 660.0f;
        if (pw < 400.0f) pw = 400.0f;
        float x0 = ((float)g_width - pw) * 0.5f, y0 = ((float)g_height - ph) * 0.5f;
        if (brushHelp) rt->FillRectangle(D2D1::RectF(x0, y0, x0 + pw, y0 + ph), brushHelp.Get());

        const wchar_t* colL =
            L"【操作】\n"
            L"  鼠标移动        转视角\n"
            L"  W A S D         移动\n"
            L"  Space           跳跃（生存）/ 上升（旁观）\n"
            L"  Shift           疾跑\n"
            L"  Q / E           下降 / 上升（旁观）\n"
            L"  左键 / 右键     放置方块 / 挖掘方块\n"
            L"  滚轮            切换手持方块\n"
            L"  Esc             释放鼠标 / 退出\n"
            L"\n"
            L"【模式】\n"
            L"  M               生存（重力 + 碰撞）\n"
            L"  N               旁观（自由飞行）\n"
            L"\n"
            L"【画面】\n"
            L"  O               太阳阴影 开 / 关\n"
            L"  左上角 HUD      帧率 / 坐标 / 区块数 / 当前时间\n"
            L"\n"
            L"【世界】\n"
            L"  区块 16×16×1024，按需生成并写入 .map\n"
            L"  已探索区域不会重新生成，换 Mod 请新建世界\n";

        const wchar_t* colR =
            L"【控制台】  ` 反引号 打开/关闭，Enter 执行\n"
            L"  /time set <0-24>   设置时间\n"
            L"                     0=午夜 6=日出 12=正午 18=日落\n"
            L"  /time              显示当前时间与用法\n"
            L"\n"
            L"  /cl mak <a|b|g|x> <拉伸x100> <砧x100>\n"
            L"      在当前空域快速演变一朵积雨云\n"
            L"      （约 6 秒成形，保持 90 秒后回落）\n"
            L"      a = α 尺度（中尺度对流系统）\n"
            L"      b = β 尺度（多单体）\n"
            L"      g = γ 尺度（单体积雨云）\n"
            L"      x = 尺度随机\n"
            L"      例 /cl mak a 185 010  浓积云（塔起、砧冒头）\n"
            L"         /cl mak b 210 025  秃积雨云（塔顶秃）\n"
            L"         /cl mak a 175 090  砧状积雨云（砧铺开）\n"
            L"         /cl mak g 105 070  消散阶段\n"
            L"\n"
            L"【Mod：赛博废墟巨构】\n"
            L"  1. 运行 HXVoxel_mod.exe\n"
            L"  2. 地形生成设置里勾选「赛博废墟巨构」\n"
            L"  3. 导出 Mod 包 → mods/<名字>/mod.json\n"
            L"  4. 启动游戏时选择该 mod.json\n"
            L"  5. 选择「新建世界」才会生效\n"
            L"\n"
            L"  alt+ctrl+L      本说明\n";

        float colW = (pw - 70.0f) * 0.5f;
        if (brushText) {
            rt->DrawText(colL, (UINT32)wcslen(colL), g_textFormat.Get(),
                         D2D1::RectF(x0 + 26.0f, y0 + 18.0f, x0 + 26.0f + colW, y0 + ph - 12.0f),
                         brushText.Get());
            rt->DrawText(colR, (UINT32)wcslen(colR), g_textFormat.Get(),
                         D2D1::RectF(x0 + 44.0f + colW, y0 + 18.0f, x0 + pw - 20.0f, y0 + ph - 12.0f),
                         brushText.Get());
        }
    }

    // ---- 控制台（` 打开，/time set 0-24） ----
    if (g_consoleOpen) {
        ComPtr<ID2D1SolidColorBrush> brushPanel;
        rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.72f), brushPanel.GetAddressOf());
        float top = (float)g_height - 220.0f;
        if (top < 0.0f) top = 0.0f;
        rt->FillRectangle(D2D1::RectF(0.0f, top, (float)g_width, (float)g_height), brushPanel.Get());

        std::wstring logw;
        for (size_t i = 0; i < g_cmdLog.size(); i++) {
            for (char c : g_cmdLog[i]) logw.push_back((wchar_t)(unsigned char)c);
            logw.push_back(L'\n');
        }
        if (!logw.empty() && brushText)
            rt->DrawText(logw.c_str(), (UINT32)logw.size(), g_textFormat.Get(),
                         D2D1::RectF(16, top + 10, (float)g_width - 16, top + 150), brushText.Get());

        wchar_t input[220];
        wchar_t textw[200];
        int n = 0;
        for (char* p = g_consoleText; *p && n < 190; ++p) textw[n++] = (wchar_t)(unsigned char)*p;
        textw[n] = 0;
        swprintf_s(input, 220, L"> %s_", textw);
        if (brushText) {
            rt->DrawText(input, (UINT32)wcslen(input), g_textFormat.Get(),
                         D2D1::RectF(16, top + 160, (float)g_width - 16, top + 210), brushText.Get());
        }
        if (brushShadow) {
            const wchar_t* hint = L"Backtick opens console   /time set <0-24>   Enter runs   Esc closes";
            rt->DrawText(hint, (UINT32)wcslen(hint), g_textFormat.Get(),
                         D2D1::RectF(16, top + 186, (float)g_width - 16, top + 216), brushShadow.Get());
        }
    }

    rt->EndDraw();
}

static void renderFrame(float fps) {
    (void)fps;
    static bool s_shaderReported = false;
    if (!s_shaderReported) {
        s_shaderReported = true;
        printf("[SHADER] prebuilt = %d/12 (0 = fell back to runtime compile)\n", g_prebuiltShaderCount);
        fflush(stdout);
    }

    // 1. 先声明 clearColor (使用 Mod 天空色)
    float clearColor[4] = { 
        g_modSettings.skyColor[0], 
        g_modSettings.skyColor[1], 
        g_modSettings.skyColor[2], 
        1.0f 
    };

    // 2. 绑定离屏 RT 并清屏
    ID3D11RenderTargetView* offRtvs[] = { g_offscreenRTV.Get() };
    g_context->OMSetRenderTargets(1, offRtvs, g_offscreenDSV.Get());
    g_context->ClearRenderTargetView(g_offscreenRTV.Get(), clearColor);
    g_context->ClearDepthStencilView(g_offscreenDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    // 3. 基础渲染状态
    g_context->RSSetState(g_rasterState.Get());
    D3D11_VIEWPORT vp = {};
    vp.Width = (float)g_width; vp.Height = (float)g_height;
    vp.MinDepth = 0; vp.MaxDepth = 1;
    g_context->RSSetViewports(1, &vp);

    XMFLOAT3 eyePos = G::camPos;
    if (G::playerMode == 1) eyePos.y += PLAYER_EYE_HEIGHT;

    XMVECTOR eye = XMLoadFloat3(&eyePos);
    XMFLOAT3 dir(sinf(G::yaw)*cosf(G::pitch), sinf(G::pitch),
                 cosf(G::yaw)*cosf(G::pitch));
    XMVECTOR dirV = XMLoadFloat3(&dir);
    XMMATRIX view = XMMatrixLookToLH(eye, dirV, XMVectorSet(0,1,0,0));
    XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(75.0f),
                                             (float)g_width / g_height, 0.1f, 2000.0f);

    XMMATRIX vpMat = view * proj;
    FrustumPlane planes[6];
    extractFrustumPlanes(vpMat, planes);

    PerFrameCB cb;
    cb.world = XMMatrixIdentity();
    cb.view = view;
    cb.proj = proj;
    // 光线从东方(+X) 25度斜向下射来。
    // 数学换算：X = cos(25°) ≈ 0.906, Y = sin(25°) ≈ 0.423
    // 因为 gLightDir 代表光线传播方向，所以是负值
    // 45度角的光源方向，0.707 是 cos/sin 45度 的常数
    cb.lightDir = XMFLOAT3(-0.707f, -0.707f, 0.0f);
    // 阳光给个正常的 0.9
    cb.lightColor   = XMFLOAT3(1.05f, 1.00f, 0.95f);  // 阳光稍强，拉开明暗（原 0.9）
    cb.ambientColor = XMFLOAT3(0.28f, 0.30f, 0.36f);  // 环境光降一点，去灰（原 0.35）
    cb.cameraPos = eyePos;
    cb.depthFadeStart = -50.0f;
    cb.depthFadeEnd   =  60.0f;

    XMFLOAT3 camRight(cosf(G::yaw), 0.0f, -sinf(G::yaw));
    XMVECTOR upV = XMVector3Cross(dirV, XMLoadFloat3(&camRight));
    XMFLOAT3 camUp;
    XMStoreFloat3(&camUp, XMVector3Normalize(upV));

    cb.cameraRight = camRight;
    cb.cameraUp = camUp;

    if (g_modSettings.loaded && g_modSettings.fogEnable) {
        cb.skyZenithColor = XMFLOAT3(0.2f, 0.4f, 0.8f);
        cb.skyHorizonColor = XMFLOAT3(g_modSettings.fogColor[0], g_modSettings.fogColor[1], g_modSettings.fogColor[2]);
        cb.fogDensity = g_modSettings.fogDensity * 0.05f;
        cb.godRayIntensity = 2.5f;
    } else {
        cb.skyZenithColor = XMFLOAT3(0.2f, 0.4f, 0.8f);
        cb.skyHorizonColor = XMFLOAT3(0.5f, 0.7f, 0.9f); // 更清澈的淡蓝色
        cb.fogDensity = 0.00045f;
        cb.godRayIntensity = 0.0f;
    }

    D3D11_MAPPED_SUBRESOURCE mapped;
    g_context->Map(g_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    memcpy(mapped.pData, &cb, sizeof(cb));
    g_context->Unmap(g_cbuffer.Get(), 0);

    // ================= ★ 昼夜循环 / 太阳 / 阴影 / 大气 =================
    static auto s_cloudClock = chrono::steady_clock::now();
    float renderTime = chrono::duration<float>(chrono::steady_clock::now() - s_cloudClock).count();
    g_renderTimeNow = renderTime;

    // 一天 720 秒；g_timeOfDay 用小时表示，控制台 /time set 直接改它
    static double s_prevT = -1.0;
    float dtSec = (s_prevT < 0.0) ? 0.0f : (float)(renderTime - s_prevT);
    s_prevT = renderTime;
    g_timeOfDay += dtSec * (24.0f / 720.0f);
    if (g_timeOfDay >= 24.0f) g_timeOfDay -= 24.0f;

    // 6 点东方地平线、12 点头顶、18 点西方地平线
    float ang = (g_timeOfDay - 6.0f) / 24.0f * 6.2831853f;
    XMFLOAT3 sunDirToSun(cosf(ang) * 0.55f, sinf(ang), cosf(ang) * 0.83f);
    {
        float sl = sqrtf(sunDirToSun.x*sunDirToSun.x + sunDirToSun.y*sunDirToSun.y + sunDirToSun.z*sunDirToSun.z);
        sunDirToSun.x /= sl; sunDirToSun.y /= sl; sunDirToSun.z /= sl;
    }

    float sunUp  = sunDirToSun.y > 0.0f ? sunDirToSun.y : 0.0f;
    // 昼夜过渡带放宽到 ±0.18：日落之后还有一段余光，不会一刀切到全黑
    float dayAmt = (sunDirToSun.y + 0.18f) / 0.36f;
    dayAmt = dayAmt < 0.0f ? 0.0f : (dayAmt > 1.0f ? 1.0f : dayAmt);
    dayAmt = dayAmt * dayAmt * (3.0f - 2.0f * dayAmt);
    float nightAmt = 1.0f - dayAmt;
    bool  isNight = (sunDirToSun.y < -0.10f);

    // 夜晚主光换成月亮（方向与太阳相反）
    XMFLOAT3 lightDir = sunDirToSun;
    if (isNight) { lightDir.x = -lightDir.x; lightDir.y = -lightDir.y; lightDir.z = -lightDir.z; }

    auto lerp3 = [](XMFLOAT3 a, XMFLOAT3 b, float t) {
        return XMFLOAT3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
    };
    // 严重阉割红调：低角度也只用"暖灰"，不给饱和橙红
    XMFLOAT3 sunLow(0.62f, 0.60f, 0.58f), sunHigh(1.30f, 1.26f, 1.18f);
    XMFLOAT3 sunCol = lerp3(sunLow, sunHigh, sunUp);
    float    sunPow = 0.12f + 1.40f * dayAmt;

    XMFLOAT3 ambLow(0.055f, 0.070f, 0.110f), ambHigh(0.36f, 0.42f, 0.52f);
    XMFLOAT3 ambCol = lerp3(ambLow, ambHigh, dayAmt);

    XMFLOAT3 lightCol = sunCol;
    float    lightPow = sunPow;
    if (isNight) {
        lightCol = XMFLOAT3(0.18f, 0.21f, 0.28f);   // 月光：冷、弱
        lightPow = 0.25f;
    }

    XMVECTOR sunDirV = XMLoadFloat3(&lightDir);
    XMVECTOR shadowCenter = XMLoadFloat3(&eyePos) + XMLoadFloat3(&dir) * 140.0f;
    XMVECTOR sunEye = shadowCenter - sunDirV * 900.0f;
    // 正午时视线几乎垂直，up 向量要换一个，否则 LookAt 退化
    XMVECTOR upVec = (fabsf(lightDir.y) > 0.98f) ? XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
    XMMATRIX sunView = XMMatrixLookAtLH(sunEye, shadowCenter, upVec);
    XMMATRIX sunProj = XMMatrixOrthographicLH(560.0f, 560.0f, 1.0f, 1800.0f);
    XMMATRIX sunVP = sunView * sunProj;

    SunCB sunCB;
    ZeroMemory(&sunCB, sizeof(sunCB));
    sunCB.sunVP = sunVP;
    sunCB.shadowParams = XMFLOAT4(g_shadowsEnabled ? 1.0f : 0.0f,
                                  1.0f / (float)SHADOW_SIZE, 0.0018f, 1.6f);
    sunCB.sunDir = XMFLOAT4(lightDir.x, lightDir.y, lightDir.z, 0.9995f);
    sunCB.sunIrradiance = XMFLOAT4(lightCol.x * lightPow, lightCol.y * lightPow,
                                   lightCol.z * lightPow, 1.0f);   // a = 曝光
    sunCB.ambientSky    = XMFLOAT4(ambCol.x, ambCol.y, ambCol.z, 1.0f);
    sunCB.ambientGround = XMFLOAT4(ambCol.x * 0.34f, ambCol.y * 0.34f, ambCol.z * 0.36f, 1.0f);
    sunCB.celestial     = XMFLOAT4(sunDirToSun.x, sunDirToSun.y, sunDirToSun.z, nightAmt);

    // 云影图的范围（跟着玩家，按 64 格对齐，减少重烘）
    const float csHalf = 1024.0f;
    XMFLOAT2 csCenter(floorf(G::camPos.x / 64.0f) * 64.0f,
                      floorf(G::camPos.z / 64.0f) * 64.0f);
    sunCB.cloudShadow = XMFLOAT4(csCenter.x, csCenter.y, csHalf, 1.0f);

    // ===== 云的"一生"：层积云 → 高积云 → 中积云 → 浓积云 → 砧状云 → 消散 =====
    struct CloudRegime {
        float base, top, cover, cell, vst, anvil, lump, dens, ext;
    };
    static const CloudRegime kRegime[7] = {
        //  云底   云顶   云量   细胞   垂直拉伸 砧     鼓包   密度   消光
        { 430.f,  580.f, 0.52f, 1.65f, 0.55f, 0.00f, 1.05f, 0.85f, 0.065f }, // 层积云：贴底薄层
        { 500.f,  760.f, 0.30f, 4.60f, 0.90f, 0.00f, 0.90f, 0.70f, 0.060f }, // 高积云：高空碎块
        { 470.f,  820.f, 0.32f, 3.20f, 1.25f, 0.02f, 1.15f, 0.85f, 0.068f }, // 中积云：开始长塔
        { 430.f,  940.f, 0.34f, 2.70f, 1.85f, 0.10f, 1.45f, 0.95f, 0.075f }, // 浓积云：塔成形、砧未开
        { 410.f, 1010.f, 0.36f, 2.40f, 2.10f, 0.25f, 1.55f, 1.00f, 0.080f }, // 秃积雨云：塔顶秃、砧初起
        { 400.f, 1024.f, 0.42f, 2.10f, 1.75f, 0.90f, 1.30f, 0.95f, 0.075f }, // 砧状积雨云：砧铺开
        { 420.f,  900.f, 0.24f, 2.30f, 1.05f, 0.70f, 1.00f, 0.70f, 0.060f }, // 消散：塔塌、砧残留
    };
    auto smooth01 = [](float x) {
        x = x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
        return x * x * (3.f - 2.f * x);
    };

    // 每个 600 秒循环随机一种雷暴尺度：γ(2~20km 单体积雨云) / β(多单体) / α(中尺度对流系统)
    float stormScale;
    {
        uint32_t ch = (uint32_t)(int)floorf(renderTime / 600.0f) * 2654435761u;
        ch ^= ch >> 15; ch *= 2246822519u; ch ^= ch >> 13;
        float r = (float)(ch & 0xFFFFFF) / (float)0x1000000;
        stormScale = 0.62f + r * 1.05f;       // 0.62(γ) .. 1.67(α)
    }

    float cyclePos = fmodf(renderTime / 600.0f, 1.0f) * 7.0f;
    int   ri = (int)floorf(cyclePos) % 7;
    float rf = cyclePos - floorf(cyclePos);
    // 全程连续插值：云一刻不停地演变，不存在"先漂一会儿、到点再变"的停顿
    float bt = smooth01(rf);
    const CloudRegime& RA = kRegime[ri];
    const CloudRegime& RB = kRegime[(ri + 1) % 7];
    auto mixf = [bt](float a, float b) { return a + (b - a) * bt; };

    // 对流呼吸：塔顶缓慢升降，周期约 3 分钟
    // （代际循环是 50 分钟，单看一段会觉得高度一动不动；这一层专门让塔"长起来、塌下去"）
    float breath  = 0.5f + 0.5f * sinf(renderTime * 0.035f);
    float baseMix = mixf(RA.base, RB.base);
    float topMix  = mixf(RA.top,  RB.top);
    float topAnim = baseMix + (topMix - baseMix) * (0.78f + 0.40f * breath);

    float coverV = mixf(RA.cover, RB.cover);
    float extV   = mixf(RA.ext,   RB.ext);
    float densV  = mixf(RA.dens,  RB.dens);
    float vstV   = mixf(RA.vst,   RB.vst);
    float anvilV = mixf(RA.anvil, RB.anvil);
    float lumpV  = mixf(RA.lump,  RB.lump);
    float cellV  = mixf(RA.cell,  RB.cell);

    // 控制台强制形态：6 秒快速演变过去，保持 g_stormHold 秒，再用 12 秒回到自然循环
    if (g_stormOn) {
        float age = renderTime - g_stormT0;
        float fadeIn  = smooth01(age / 6.0f);
        float fadeOut = 1.0f - smooth01((age - g_stormHold) / 12.0f);
        float w = fadeIn * fadeOut;
        if (age > g_stormHold + 12.0f) g_stormOn = false;
        if (w > 0.0f) {
            stormScale = stormScale + (g_stormScaleK - stormScale) * w;
            vstV       = vstV       + (g_stormVst    - vstV)       * w;
            anvilV     = anvilV     + (g_stormAnvil  - anvilV)     * w;
            lumpV     *= (1.0f + 0.15f * w);      // 强制形态时鼓包更凶
        }
    }

    sunCB.misc  = XMFLOAT4(renderTime, coverV, extV, densV);        // 时间/云量/消光/密度
    sunCB.misc2 = XMFLOAT4(0.1f, 2000.0f, baseMix, topAnim);
    sunCB.cloudShape = XMFLOAT4(cellV / stormScale, vstV, anvilV, lumpV);

    float fogDen = (g_modSettings.loaded && g_modSettings.fogEnable)
                 ? g_modSettings.fogDensity * 0.05f : 0.00045f;
    float fogSpan = 1.0f / max(fogDen, 1e-4f);
    if (fogSpan < 220.0f)  fogSpan = 220.0f;
    if (fogSpan > 4000.0f) fogSpan = 4000.0f;
    sunCB.fogParams = XMFLOAT4(fogSpan * 0.22f, fogSpan, 85.0f, 0.28f);

    float skyLum = 0.2126f * g_modSettings.skyColor[0]
                 + 0.7152f * g_modSettings.skyColor[1]
                 + 0.0722f * g_modSettings.skyColor[2];
    if (skyLum < 0.15f) skyLum = 0.15f;
    sunCB.skyTint = XMFLOAT4(g_modSettings.skyColor[0] / skyLum,
                             g_modSettings.skyColor[1] / skyLum,
                             g_modSettings.skyColor[2] / skyLum, 0.35f);
    sunCB.screenInfo = XMFLOAT4(1.0f / (float)g_width, 1.0f / (float)g_height,
                                (float)g_width / (float)g_height,
                                tanf(XMConvertToRadians(37.5f)));

    D3D11_MAPPED_SUBRESOURCE sunMap;
    if (SUCCEEDED(g_context->Map(g_sunCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &sunMap))) {
        memcpy(sunMap.pData, &sunCB, sizeof(sunCB));
        g_context->Unmap(g_sunCB.Get(), 0);
    }

    // ---- 阴影深度 pass（只写深度，不画像素） ----
    if (g_shadowsEnabled && g_shadowDSV) {
        ID3D11ShaderResourceView* nullSrv1[] = { nullptr };
        g_context->PSSetShaderResources(1, 1, nullSrv1);   // 先解绑，免得同资源既 SRV 又 DSV

        g_context->OMSetRenderTargets(0, nullptr, g_shadowDSV.Get());
        g_context->ClearDepthStencilView(g_shadowDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
        D3D11_VIEWPORT svp = { 0.0f, 0.0f, (float)SHADOW_SIZE, (float)SHADOW_SIZE, 0.0f, 1.0f };
        g_context->RSSetViewports(1, &svp);
        g_context->RSSetState(g_rasterState.Get());
        g_context->IASetInputLayout(g_inputLayout.Get());
        g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        // 视口矩阵换成太阳正交投影：view=单位阵, proj=sunVP
        PerFrameCB scb = {};
        scb.world = XMMatrixIdentity();
        scb.view  = XMMatrixIdentity();
        scb.proj  = sunVP;
        D3D11_MAPPED_SUBRESOURCE sm2;
        if (SUCCEEDED(g_context->Map(g_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &sm2))) {
            memcpy(sm2.pData, &scb, sizeof(scb));
            g_context->Unmap(g_cbuffer.Get(), 0);
        }
        ID3D11Buffer* scbufs[] = { g_cbuffer.Get() };
        g_context->VSSetConstantBuffers(0, 1, scbufs);
        g_context->VSSetShader(g_vs.Get(), nullptr, 0);
        g_context->PSSetShader(nullptr, nullptr, 0);

        vector<ChunkMesh*> shadowMeshes;
        {
            lock_guard<mutex> lk(g_meshMutex);
            for (auto& kv : g_activeMeshes) {
                int cx = (int)(kv.first >> 32);
                int cz = (int)(kv.first & 0xFFFFFFFF);
                float dx = cx * 16.0f + 8.0f - eyePos.x;
                float dz = cz * 16.0f + 8.0f - eyePos.z;
                if (dx * dx + dz * dz > 340.0f * 340.0f) continue;   // 阴影只覆盖近处
                if (kv.second.opaque.valid) shadowMeshes.push_back(&kv.second.opaque);
            }
        }
        UINT sStride = sizeof(Vertex), sOffset = 0;
        for (ChunkMesh* m : shadowMeshes) {
            g_context->IASetVertexBuffers(0, 1, m->vb.GetAddressOf(), &sStride, &sOffset);
            g_context->IASetIndexBuffer(m->ib.Get(), DXGI_FORMAT_R32_UINT, 0);
            g_context->DrawIndexed(m->indexCount, 0, 0);
        }

        // 恢复主渲染目标并清屏
        g_context->OMSetRenderTargets(1, offRtvs, g_offscreenDSV.Get());
        g_context->ClearRenderTargetView(g_offscreenRTV.Get(), clearColor);
        g_context->ClearDepthStencilView(g_offscreenDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
        g_context->RSSetViewports(1, &vp);

        // 主 pass 的常量缓冲刚被阴影 pass 覆盖，写回来
        if (SUCCEEDED(g_context->Map(g_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &sm2))) {
            memcpy(sm2.pData, &cb, sizeof(cb));
            g_context->Unmap(g_cbuffer.Get(), 0);
        }
    }

    UINT stride = sizeof(Vertex), offset = 0;
    g_context->IASetInputLayout(g_inputLayout.Get());
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11Buffer* cbufs[] = { g_cbuffer.Get(), g_sunCB.Get() };
    g_context->VSSetConstantBuffers(0, 2, cbufs);
    g_context->PSSetConstantBuffers(0, 2, cbufs);

    ID3D11ShaderResourceView* srvs[] = { g_texArraySRV.Get(), g_shadowSRV.Get() };
    g_context->PSSetShaderResources(0, 2, srvs);
    ID3D11SamplerState* samps[] = { g_sampler.Get(), g_shadowSampler.Get() };
    g_context->PSSetSamplers(0, 2, samps);

    // ---- 天空背景（云改成几何之后单独一个 pass） ----
    if (g_skyPS) {
        ID3D11RenderTargetView* skyRtv[] = { g_offscreenRTV.Get() };
        g_context->OMSetRenderTargets(1, skyRtv, nullptr);
        g_context->IASetInputLayout(nullptr);
        g_context->VSSetShader(g_skyVS.Get(), nullptr, 0);
        g_context->PSSetShader(g_skyPS.Get(), nullptr, 0);
        g_context->Draw(3, 0);
        g_context->OMSetRenderTargets(1, offRtvs, g_offscreenDSV.Get());
        g_context->IASetInputLayout(g_inputLayout.Get());
    }

    // ---- 云影图：每 8 帧烘一次俯视光学厚度，供地形着色器采样 ----
    if (g_csPS && g_csRTV && g_csSRV) {
        if ((g_csFrame++ % 8) == 0) {
            ID3D11RenderTargetView* crt[] = { g_csRTV.Get() };
            g_context->OMSetRenderTargets(1, crt, nullptr);
            D3D11_VIEWPORT csvp = { 0.0f, 0.0f, (float)CS_SIZE, (float)CS_SIZE, 0.0f, 1.0f };
            g_context->RSSetViewports(1, &csvp);
            g_context->IASetInputLayout(nullptr);
            g_context->VSSetShader(g_skyVS.Get(), nullptr, 0);
            g_context->PSSetShader(g_csPS.Get(), nullptr, 0);
            g_context->Draw(3, 0);
            g_context->RSSetViewports(1, &vp);
            g_context->OMSetRenderTargets(1, offRtvs, g_offscreenDSV.Get());
            g_context->IASetInputLayout(g_inputLayout.Get());
        }
        ID3D11ShaderResourceView* cssrv[] = { g_csSRV.Get() };
        g_context->PSSetShaderResources(4, 1, cssrv);
    }

    vector<pair<uint64_t, ActiveChunk*>> opaqueList, transList;
    {
        lock_guard<mutex> lk(g_meshMutex);
        for (auto& kv : g_activeMeshes) {
            uint64_t key = kv.first;
            ActiveChunk* ac = &kv.second;
            int cx = (int)(key >> 32);
            int cz = (int)(key & 0xFFFFFFFF);
            XMFLOAT3 center(cx * 16.0f + 8.0f, (RY0 + RY1) * 0.5f, cz * 16.0f + 8.0f);
            float halfDiagXZ = 8.0f * 1.4142135f;
            float halfH = (RY1 - RY0) * 0.5f;
            float radius = sqrtf(halfDiagXZ * halfDiagXZ + halfH * halfH);
            if (!sphereInFrustum(planes, center, radius)) continue;

            float dx = center.x - eyePos.x;
            float dy = center.y - eyePos.y;
            float dz = center.z - eyePos.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);
            if (dist - radius > g_renderDistance) continue;

            if (ac->opaque.valid) opaqueList.push_back({key, ac});
            if (ac->trans.valid)  transList.push_back({key, ac});
        }
    }

    // 渲染不透明方块
    g_context->VSSetShader(g_vs.Get(), nullptr, 0);
    g_context->PSSetShader(g_ps.Get(), nullptr, 0);
    g_context->OMSetDepthStencilState(g_dssOpaque.Get(), 0);
    float bf[4] = {0,0,0,0};
    g_context->OMSetBlendState(nullptr, bf, 0xFFFFFFFF);

    for (auto& p : opaqueList) {
        ChunkMesh& m = p.second->opaque;
        g_context->IASetVertexBuffers(0, 1, m.vb.GetAddressOf(), &stride, &offset);
        g_context->IASetIndexBuffer(m.ib.Get(), DXGI_FORMAT_R32_UINT, 0);
        g_context->DrawIndexed(m.indexCount, 0, 0);
    }

    // 排序透明方块
    sort(transList.begin(), transList.end(),
         [&eyePos](const pair<uint64_t, ActiveChunk*>& a, const pair<uint64_t, ActiveChunk*>& b) {
        int acx = (int)(a.first >> 32), acz = (int)(a.first & 0xFFFFFFFF);
        int bcx = (int)(b.first >> 32), bcz = (int)(b.first & 0xFFFFFFFF);
        float ax = acx * 16.0f + 8.0f, az = acz * 16.0f + 8.0f;
        float bx = bcx * 16.0f + 8.0f, bz = bcz * 16.0f + 8.0f;
        float da = (ax - eyePos.x) * (ax - eyePos.x) + (az - eyePos.z) * (az - eyePos.z);
        float db = (bx - eyePos.x) * (bx - eyePos.x) + (bz - eyePos.z) * (bz - eyePos.z);
        return da > db;
    });

    // 渲染透明方块
    g_context->VSSetShader(g_vs.Get(), nullptr, 0);
    g_context->PSSetShader(g_psTrans.Get(), nullptr, 0);
    g_context->OMSetDepthStencilState(g_dssTrans.Get(), 0);
    g_context->OMSetBlendState(g_blendState.Get(), bf, 0xFFFFFFFF);

    for (auto& p : transList) {
        ChunkMesh& m = p.second->trans;
        g_context->IASetVertexBuffers(0, 1, m.vb.GetAddressOf(), &stride, &offset);
        g_context->IASetIndexBuffer(m.ib.Get(), DXGI_FORMAT_R32_UINT, 0);
        g_context->DrawIndexed(m.indexCount, 0, 0);
    }

    // ---- 粒子 ----
    {
        D3D11_MAPPED_SUBRESOURCE mapVB;
        if (SUCCEEDED(g_context->Map(g_particleVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapVB))) {
            ParticleVertex* v = (ParticleVertex*)mapVB.pData;
            static const float corners[4][2] = {{-1,-1},{1,-1},{1,1},{-1,1}};

            int count = 0;
            for (int i = 0; i < MAX_PARTICLES && count < MAX_PARTICLES; i++) {
                Particle& p = g_particles[i];
                if (!p.active) continue;
                float lr = p.life / p.maxLife;
                float alpha = (lr > 0.5f) ? 1.0f : (lr * 2.0f);
                for (int c = 0; c < 4; c++) {
                    ParticleVertex& pv = v[count*4 + c];
                    pv.center = p.pos;
                    pv.size = p.size;
                    pv.corner = XMFLOAT2(corners[c][0], corners[c][1]);
                    pv.color = p.color;
                    pv.alpha = alpha;
                }
                count++;
            }
            g_context->Unmap(g_particleVB.Get(), 0);

            if (count > 0) {
                cb.cameraRight = camRight;
                cb.cameraUp = camUp;
                D3D11_MAPPED_SUBRESOURCE m2;
                g_context->Map(g_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m2);
                memcpy(m2.pData, &cb, sizeof(cb));
                g_context->Unmap(g_cbuffer.Get(), 0);

                // 设置粒子专属的渲染状态
                g_context->RSSetState(g_rasterNoCull.Get());
                g_context->IASetInputLayout(g_particleLayout.Get());
                
                // ★ 核心修复：粒子的 stride 必须是 sizeof(ParticleVertex)！
                UINT particleStride = sizeof(ParticleVertex);
                UINT particleOffset = 0;
                g_context->IASetVertexBuffers(0, 1, g_particleVB.GetAddressOf(), &particleStride, &particleOffset);
                
                g_context->IASetIndexBuffer(g_particleIB.Get(), DXGI_FORMAT_R32_UINT, 0);
                g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                g_context->VSSetShader(g_particleVS.Get(), nullptr, 0);
                g_context->PSSetShader(g_particlePS.Get(), nullptr, 0);
                g_context->OMSetDepthStencilState(g_dssTrans.Get(), 0);
                g_context->OMSetBlendState(g_blendState.Get(), bf, 0xFFFFFFFF);
                g_context->DrawIndexed(count * 6, 0, 0);
            }
        }
    }

    // ================= ★ 体积云：半分辨率 + 场景深度遮挡 =================
    // 放在几何之后，读场景深度裁剪步进范围：
    //   地形在云前面 → 云被裁掉；云在更近处 → 云正常盖在远处的山/天之上
    if (g_cloudPS && g_cloudRTV && g_compPS && g_offscreenDepthSRV) {
        float bfZero[4] = { 0, 0, 0, 0 };

        ID3D11RenderTargetView* crtv[] = { g_cloudRTV.Get() };
        g_context->OMSetRenderTargets(1, crtv, nullptr);   // ← 必须先把深度解绑
        ID3D11ShaderResourceView* dsrv3[] = { g_offscreenDepthSRV.Get() };
        g_context->PSSetShaderResources(3, 1, dsrv3);      // 再绑深度 SRV，否则会被自动解绑读到 0
        D3D11_VIEWPORT cvp = { 0.0f, 0.0f,
                               (float)max(1, g_width / 2), (float)max(1, g_height / 2),
                               0.0f, 1.0f };
        g_context->RSSetViewports(1, &cvp);
        g_context->IASetInputLayout(nullptr);
        g_context->VSSetShader(g_skyVS.Get(), nullptr, 0);
        g_context->PSSetShader(g_cloudPS.Get(), nullptr, 0);
        g_context->Draw(3, 0);
        g_context->RSSetViewports(1, &vp);

        // 合成回主画面（按 alpha 混合）
        ID3D11RenderTargetView* ortv[] = { g_offscreenRTV.Get() };
        g_context->OMSetRenderTargets(1, ortv, nullptr);
        g_context->OMSetBlendState(g_blendState.Get(), bfZero, 0xFFFFFFFF);
        ID3D11ShaderResourceView* csrv1[] = { g_cloudSRV.Get() };
        g_context->PSSetShaderResources(1, 1, csrv1);       // gCloudTex 在 t1
        g_context->PSSetShader(g_compPS.Get(), nullptr, 0);
        g_context->Draw(3, 0);
        ID3D11ShaderResourceView* nullSrv1[] = { nullptr };
        g_context->PSSetShaderResources(1, 1, nullSrv1);
        g_context->PSSetShaderResources(3, 1, nullSrv1);
        g_context->OMSetBlendState(nullptr, bfZero, 0xFFFFFFFF);
    }

    // ================= 后处理阶段 =================

    // 解绑所有 RTV（防止冲突）
    ID3D11RenderTargetView* nullRTV[] = { nullptr };
    g_context->OMSetRenderTargets(1, nullRTV, nullptr);

    // 绑定回主屏幕
    ID3D11RenderTargetView* mainRtvs[] = { g_rtv.Get() };
    g_context->OMSetRenderTargets(1, mainRtvs, nullptr);
    
    // 设置全屏渲染状态
    g_context->IASetInputLayout(nullptr);
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_context->VSSetShader(g_fsVS.Get(), nullptr, 0);
    g_context->PSSetShader(g_fsPS.Get(), nullptr, 0);
    
    ID3D11ShaderResourceView* postSrvs[] = { g_offscreenSRV.Get() };
    g_context->PSSetShaderResources(0, 1, postSrvs);
    ID3D11SamplerState* postSamps[] = { g_fsSampler.Get() };
    g_context->PSSetSamplers(0, 1, postSamps);

    // 绘制全屏三角形 (ACES色调映射)
    g_context->Draw(3, 0); 

    // 解绑，准备绘制 HUD
    ID3D11RenderTargetView* nullRTV2[] = { nullptr };
    g_context->OMSetRenderTargets(1, nullRTV2, nullptr);
    g_context->Flush();
    
    // 绘制 HUD
    drawHudAndCrosshair(fps);

    // 提交显示
    g_swapChain->Present(1, 0);
}

// ============================================================
// Section 13. 输入
// ============================================================
static void captureMouse(HWND hwnd, bool on) {
    if (on) {
        SetCapture(hwnd);
        RECT r;
        GetClientRect(hwnd, &r);
        POINT tl = { r.left, r.top };
        POINT br = { r.right, r.bottom };
        ClientToScreen(hwnd, &tl);
        ClientToScreen(hwnd, &br);
        RECT cr = { tl.x, tl.y, br.x, br.y };
        ClipCursor(&cr);
        ShowCursor(FALSE);
        G::mouseCaptured = true;

        int cx = (r.right + r.left) / 2;
        int cy = (r.bottom + r.top) / 2;
        POINT c = { cx, cy };
        ClientToScreen(hwnd, &c);
        SetCursorPos(c.x, c.y);
        G::lastMouseX = cx;
        G::lastMouseY = cy;
    } else {
        ReleaseCapture();
        ClipCursor(nullptr);
        ShowCursor(TRUE);
        G::mouseCaptured = false;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
        case WM_KEYDOWN:
            if (w == 'L' && (GetKeyState(VK_MENU) & 0x8000) && (GetKeyState(VK_CONTROL) & 0x8000)) {
                g_helpOpen = !g_helpOpen;        // alt+ctrl+L：控制台说明
                return 0;
            }
            if (w == VK_OEM_3) {                 // ` 开关控制台
                g_consoleOpen = !g_consoleOpen;
                g_consoleText[0] = 0;
                printf("[CONSOLE] %s\n", g_consoleOpen ? "open" : "closed");
                return 0;
            }
            if (g_consoleOpen) {                 // 控制台打开时吞掉所有按键，避免人物乱跑
                if (w == VK_ESCAPE) g_consoleOpen = false;
                return 0;
            }
            if (w < 256) {
                bool wasDown = G::keys[w];
                G::keys[w] = true;
                if (!wasDown) {
                    if (w == 'M') switchMode(1);
                    else if (w == 'N') switchMode(0);
                    else if (w == 'O') {
                        g_shadowsEnabled = !g_shadowsEnabled;
                        printf("[FX] Sun shadows: %s\n", g_shadowsEnabled ? "ON" : "OFF");
                    }
                }
            }
            if (w == VK_ESCAPE) {
                if (G::mouseCaptured) captureMouse(hwnd, false);
                else PostQuitMessage(0);
            }
            return 0;

        case WM_CHAR: {
            if (!g_consoleOpen) return 0;
            if (w == 96) return 0;               // 打开控制台的那一下反引号，不要塞进输入框
            if (w == '\r') {
                execConsoleLine(g_consoleText);
                g_consoleText[0] = 0;
            } else if (w == '\b') {
                size_t n = strlen(g_consoleText);
                if (n > 0) g_consoleText[n - 1] = 0;
            } else if (w >= 32 && w < 127) {
                size_t n = strlen(g_consoleText);
                if (n < 150) { g_consoleText[n] = (char)w; g_consoleText[n + 1] = 0; }
            }
            return 0;
        }

        case WM_KEYUP:
            if (w < 256) G::keys[w] = false;
            return 0;

        case WM_LBUTTONDOWN:
            if (!G::mouseCaptured) captureMouse(hwnd, true);
            else G::leftMouseDown = true;
            return 0;
        case WM_RBUTTONDOWN:
            if (G::mouseCaptured) G::rightMouseDown = true;
            return 0;
        case WM_LBUTTONUP:
            G::leftMouseDown = false;
            return 0;
        case WM_RBUTTONUP:
            G::rightMouseDown = false;
            return 0;

        case WM_MOUSEWHEEL: {
            if (!G::mouseCaptured) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(w);
            if (delta > 0) {
                G::heldBlockIndex = (G::heldBlockIndex + 1) % g_selectableCount;
            } else if (delta < 0) {
                G::heldBlockIndex = (G::heldBlockIndex - 1 + g_selectableCount) % g_selectableCount;
            }
            G::heldBlock = g_selectableBlocks[G::heldBlockIndex];
            return 0;
        }

        case WM_MOUSEMOVE: {
            int mx = GET_X_LPARAM(l);
            int my = GET_Y_LPARAM(l);

            if (G::mouseCaptured) {
                int dx = mx - G::lastMouseX;
                int dy = my - G::lastMouseY;

                G::yaw   += dx * 0.005f;
                G::pitch -= dy * 0.005f;
                G::pitch  = max(-1.5f, min(1.5f, G::pitch));

                RECT r;
                GetClientRect(hwnd, &r);
                int cx = (r.right + r.left) / 2;
                int cy = (r.bottom + r.top) / 2;
                POINT c = { cx, cy };
                ClientToScreen(hwnd, &c);
                SetCursorPos(c.x, c.y);

                G::lastMouseX = cx;
                G::lastMouseY = cy;
            } else {
                G::lastMouseX = mx;
                G::lastMouseY = my;
            }
            return 0;
        }

        case WM_KILLFOCUS:
            if (G::mouseCaptured) captureMouse(hwnd, false);
            for (int i = 0; i < 256; i++) G::keys[i] = false;
            G::leftMouseDown = G::rightMouseDown = false;
            return 0;

        case WM_DESTROY:
            captureMouse(hwnd, false);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, msg, w, l);
}

// ============================================================
// Section 14. 主程序
// ============================================================
static uint64_t makeRandomSeed() {
    std::random_device rd;
    uint64_t a = ((uint64_t)rd() << 32) | (uint64_t)rd();
    uint64_t b = (uint64_t)chrono::high_resolution_clock::now()
                     .time_since_epoch().count();
    uint64_t c = (uint64_t)GetTickCount64() * 0x9E3779B97F4A7C15ULL;
    uint64_t s = a ^ b ^ c;
    if (s == 0) s = 0xFEEDFACE12345678ULL;
    return s;
}

enum class StartChoice { CreateNew, OpenExisting, Cancelled };

static StartChoice askStartChoice() {
    int r = MessageBoxW(nullptr,
        L"请选择操作：\n\n"
        L"  [是]    ——  创建新世界\n"
        L"  [否]    ——  打开已有存档 (.map)\n"
        L"  [取消]  ——  退出",
        L"Voxel World — 启动",
        MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON1);

    if (r == IDYES) return StartChoice::CreateNew;
    if (r == IDNO)  return StartChoice::OpenExisting;
    return StartChoice::Cancelled;
}

static wstring askNewPath() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[MAX_PATH];
    swprintf_s(buf, MAX_PATH, L"%04d%02d%02d%02d%02d.map",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"Voxel Map (*.map)\0*.map\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"map";
    ofn.lpstrTitle = L"输入新世界文件名";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameW(&ofn)) return wstring(buf);
    return wstring();
}

static wstring askOpenPath() {
    wchar_t buf[MAX_PATH] = L"";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"Voxel Map (*.map)\0*.map\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"map";
    ofn.lpstrTitle = L"选择要加载的存档";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn)) return wstring(buf);
    return wstring();
}

void LoadModConfig(const std::string& modPath) {
    std::ifstream f(modPath);
    if (!f.is_open()) return;
    
    try {
        json j;
        f >> j;
        
        if (j.contains("Sky") && j["Sky"].contains("ColorR")) {
            g_modSettings.skyColor[0] = j["Sky"]["ColorR"];
            g_modSettings.skyColor[1] = j["Sky"]["ColorG"];
            g_modSettings.skyColor[2] = j["Sky"]["ColorB"];
        }
        
        if (j.contains("Fog")) {
            g_modSettings.fogEnable = j["Fog"]["Enable"];
            g_modSettings.fogDensity = j["Fog"]["Density"];
            g_modSettings.fogColor[0] = j["Fog"]["ColorR"];
            g_modSettings.fogColor[1] = j["Fog"]["ColorG"];
            g_modSettings.fogColor[2] = j["Fog"]["ColorB"];
        }
        
        if (j.contains("Terrain")) {
            g_modSettings.noiseAmplitude = j["Terrain"]["NoiseAmplitude"];
            g_modSettings.flatMode = j["Terrain"]["FlatMode"];
            // ★ 新增（加上容错判断）
            if (j["Terrain"].contains("NoHeightLimit")) g_modSettings.noHeightLimit = j["Terrain"]["NoHeightLimit"];
            if (j["Terrain"].contains("GridMode")) g_modSettings.gridMode = j["Terrain"]["GridMode"];
            // ★ 赛博废墟巨构（旧 Mod 没有这个字段时保持关闭）
            if (j["Terrain"].contains("CyberRuinMode")) g_modSettings.cyberRuinMode = j["Terrain"]["CyberRuinMode"];

            // ★ 赛博废墟巨构：拉开可视距离，否则站在巨构群里什么都看不出来
            if (g_modSettings.cyberRuinMode) {
                g_loadRadius     = 14;                                   // 224 格加载半径
                g_unloadRadius   = 18;
                g_renderDistance = g_loadRadius * CHUNK_SIZE * 1.5f;     // 336 格
                printf("[MOD] Cyber ruin view distance: %d chunks (~%d blocks)\n",
                       g_loadRadius, g_loadRadius * CHUNK_SIZE);
            }
        }
        
        g_modSettings.loaded = true;
        printf("[MOD] 成功加载 Mod 配置: %s\n", modPath.c_str());
    } catch (std::exception& e) {
        printf("[MOD] 加载 Mod 失败: %s\n", e.what());
    }
}

// 弹出文件选择框来加载 Mod
void PromptAndLoadMod() {
    OPENFILENAMEW ofn = {};
    wchar_t szFile[260] = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = L"Mod Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn) == TRUE) {
        char path[260];
        WideCharToMultiByte(CP_UTF8, 0, ofn.lpstrFile, -1, path, 260, NULL, NULL);
        LoadModConfig(path); // 调用你之前写好的加载函数
    }
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);   // 无缓冲：日志丢了不好查
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    SetProcessDPIAware();
    auto tStart = chrono::steady_clock::now();

    initBlockInfo();

    // ===== 替换为文件选择框 =====
    PromptAndLoadMod(); 
    // ============================

    StartChoice startChoice = askStartChoice();
    // ... 下面的代码保持不变 ...
    // ... 下面的代码保持不变 ...
    if (startChoice == StartChoice::Cancelled) return 0;

    wstring savePath;
    bool isNew = false;

    if (startChoice == StartChoice::CreateNew) {
        savePath = askNewPath();
        if (savePath.empty()) return 0;
        isNew = true;
    } else {
        savePath = askOpenPath();
        if (savePath.empty()) return 0;
        isNew = false;
    }

    printf("[SAVE] Path: %ls  (isNew=%d)\n", savePath.c_str(), (int)isNew);

    if (isNew) {
        G::seed = makeRandomSeed();
        //G::seed = 0x1234567812345678ULL;  // 固定种子，便于复现
        reseedAllNoise(G::seed);
        rollTuning(G::seed);
        generateCanyons(G::seed);
        generateTubes(G::seed);
        G::camPos = XMFLOAT3(0.5f, 200.0f, 0.5f);

        FILE* f = _wfopen(savePath.c_str(), L"w+b");
        if (!f) {
            MessageBoxW(nullptr, L"无法创建文件。", L"错误", MB_OK | MB_ICONERROR);
            return 1;
        }
        Save::FileHeader h = {};
        memcpy(h.magic, Save::MAGIC, 8);
        h.version = Save::VERSION;
        h.seed = G::seed;
        h.tuning = g_tuning;
        h.spawnX = 0;
        h.spawnY = 200;
        h.spawnZ = 0;
        fwrite(&h, sizeof(h), 1, f);
        fclose(f);

        if (!Save::g_store.open(savePath, false)) return 1;
        printf("[SAVE] Created new world seed=%llX\n", (unsigned long long)G::seed);
    } else {
        if (!Save::g_store.open(savePath, false)) {
            MessageBoxW(nullptr, L"无法加载存档。", L"错误", MB_OK | MB_ICONERROR);
            return 1;
        }
        printf("[SAVE] Loaded world seed=%llX\n", (unsigned long long)G::seed);
    }

    auto tGen = chrono::steady_clock::now();
    printf("[TIME] Init: %.2f s\n",
           chrono::duration<double>(tGen - tStart).count());

    WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"Dx11VoxelStreaming";
    RegisterClassEx(&wc);

    HWND hwnd = CreateWindowEx(0, L"Dx11VoxelStreaming",
                                L"Voxel World — Infinite Streaming",
                                WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT,
                                g_width, g_height,
                                nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);

    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    if (!initD3D(hwnd)) return 1;

    auto tD3D = chrono::steady_clock::now();
    printf("[TIME] D3D init: %.2f s\n",
           chrono::duration<double>(tD3D - tGen).count());

    printf("\n=== Controls ===\n");
    printf("  LMB      : Capture mouse / Place block\n");
    printf("  RMB      : Break block\n");
    printf("  WASD     : Move\n");
    printf("  SHIFT    : Sprint (7 blocks/sec)\n");
    printf("  SPACE    : Jump / Swim up / Fly up\n");
    printf("  M        : Survival mode (gravity + collision)\n");
    printf("  N        : Spectator mode (fly)\n");
    printf("  Q/E      : Down/Up (fly mode)\n");
    printf("  ESC      : Release mouse or Quit\n\n");

    MSG msg = {};
    auto lastTime = chrono::steady_clock::now();
    int frames = 0;
    double fpsTimer = 0;
    float fps = 0.0f;
    auto lastSaveTime = chrono::steady_clock::now();

    while (msg.message != WM_QUIT) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (msg.message == WM_QUIT) break;

        auto now = chrono::steady_clock::now();
        float dt = chrono::duration<float>(now - lastTime).count();
        if (dt > 0.1f) dt = 0.1f;
        lastTime = now;
        fpsTimer += dt;
        frames++;
        if (fpsTimer >= 1.0) {
            fps = (float)(frames / fpsTimer);
            size_t nChunks;
            {
                lock_guard<mutex> lk(G::chunksMutex);
                nChunks = G::chunks.size();
            }
            printf("[FPS] %.1f  Chunks: %zu  Mode: %s\n",
                   fps, nChunks, (G::playerMode == 1) ? "Survival" : "Spectator");
            frames = 0; fpsTimer = 0;
        }

        {
            auto since = chrono::duration<double>(now - lastSaveTime).count();
            if (since >= 2.0) {
                flushAllDirty();
                lastSaveTime = now;
            }
        }

        updateCamera(dt);
        updateParticles(dt);
        streamingUpdate();

        if (G::leftMouseDown || G::rightMouseDown) {
            XMFLOAT3 rayOrigin = G::camPos;
            if (G::playerMode == 1) rayOrigin.y += PLAYER_EYE_HEIGHT;

            XMFLOAT3 dir(sinf(G::yaw)*cosf(G::pitch), sinf(G::pitch),
                         cosf(G::yaw)*cosf(G::pitch));
            VoxelHit hit = raycastVoxel(rayOrigin, dir, 8.0f);

            if (hit.hit) {
                if (G::leftMouseDown) {
                    if (!blockIntersectsPlayer((float)hit.px, (float)hit.py, (float)hit.pz)) {
                        setBlock(hit.px, hit.py, hit.pz, G::heldBlock);
                        markChunksDirtyAround(hit.px, hit.py, hit.pz);
                    }
                    G::leftMouseDown = false;
                } else {
                    Block broken = getBlock(hit.x, hit.y, hit.z);
                    setBlock(hit.x, hit.y, hit.z, Block::AIR);
                    markChunksDirtyAround(hit.x, hit.y, hit.z);
                    spawnBlockBreakParticles(hit.x, hit.y, hit.z, broken);
                    G::rightMouseDown = false;
                }
                flushAllDirty();
            } else {
                G::leftMouseDown = false;
                G::rightMouseDown = false;
            }
        }

        renderFrame(fps);
    }

    printf("[SAVE] Flushing all dirty chunks on exit...\n");
    flushAllDirty();
    Save::g_store.flush();
    Save::g_store.close();
    printf("[SAVE] Done.\n");

    return 0;
}