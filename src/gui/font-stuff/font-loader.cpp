// C:\important\quiet\n\mimita-private-v7-a9358d95ca5050b5d062287dd41ee2e63709f9a5\src\gui\font-stuff\font-loader.cpp
#include <cstdint>
// mar 13 2026
/**
 * purpose
 * Where the .fnt loading goes

Create a separate file:

src/gui/font-stuff/font-loader.cpp

Example functions:

bool loadFontAtlas()
bool loadFontGlyphs()

Call them once at startup.
 */

#include "font-glyph.h"
#include "font-loader.h"
#include "game/gl-resource-bridge-module.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>
#include "render/render-command.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

// do not define stb image implementation here 
// it only goes in C:\important\quiet\n\mimita-private-v7-a9358d95ca5050b5d062287dd41ee2e63709f9a5\src\utils\stb_image_impl.cpp
#include "stb_image.h"

// here so that we can print dir mar 14 2026

Glyph gGlyphs[256];

std::uint32_t gFontTex = 0;
std::uint32_t gFontPages[8] = {};
int gFontPageCount = 0;

// font-loader.cpp (the only definition) of guivao and guivbo
std::uint32_t guiVAO = 0;
std::uint32_t guiVBO = 0;

int atlasWidth = 0;
int atlasHeight = 0;
int fontLineHeight = 48;
int fontBase = 38;

static bool gFontReady = false;
static std::unordered_map<unsigned int, Glyph> gGlyphMap;
static std::unordered_map<unsigned long long, int> gKerning;

// Runtime font family / dynamic TTF state.
std::uint32_t gBitmapFontPages[8] = {};
int gBitmapPageCount = 0;
int gBitmapAtlasWidth = 0;
int gBitmapAtlasHeight = 0;
Glyph gDynamicGlyphs[256];
bool gDynamicGlyphPresent[256] = {};
std::uint32_t gDynamicFontTex = 0;
int gDynamicAtlasW = 1024;
int gDynamicAtlasH = 1024;
bool gDynamicFontBuilt = false;
std::string gActiveFontFamily = "default";
std::vector<unsigned char> gDroidTtfBytes;

static int readIntField(const char* line, const char* key, int fallback = 0)
{
    const char* p = strstr(line, key);
    if (!p) return fallback;
    p += strlen(key);
    return atoi(p);
}

static bool readQuotedField(const char* line, const char* key, char* out, size_t outSize)
{
    const char* p = strstr(line, key);
    if (!p) return false;
    p += strlen(key);
    const char* end = strchr(p, '"');
    if (!end) return false;
    size_t n = (size_t)(end - p);
    if (n >= outSize) n = outSize - 1;
    memcpy(out, p, n);
    out[n] = 0;
    return true;
}

static std::uint32_t loadFontAtlasPage(const char* path, int pageId)
{
    printf("[FONT] Loaded atlas page request id=%d path=%s\n", pageId, path);
    int channels = 0;
    int w = 0;
    int h = 0;
    unsigned char* data = stbi_load(path, &w, &h, &channels, 4);
    if (!data || w <= 0 || h <= 0)
    {
        printf("[FONT ERROR] Failed to load atlas page %d: %s\n", pageId, path);
        if (data)
            stbi_image_free(data);
        return 0;
    }

    std::uint32_t tex = 0;
    tex = mimita::game::genTexture();
    if (!tex)
    {
        stbi_image_free(data);
        return 0;
    }
    namespace r = mimita::game::render;
    r::bindTexture(r::TextureTarget::Texture2D, tex);
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  w, h, 0, r::PixelFormat::RGBA, r::PixelType::UnsignedByte,
                  data);
    // Crisp but smooth at the small pixel sizes used by the UI; nearest
    // sampling made scaled-down small text thin/aliased and magnified text
    // blocky. Fonts are re-scaled from the 48px atlas each frame.
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::MinFilter, r::TextureValue::Linear);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::MagFilter, r::TextureValue::Linear);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::WrapS, r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::WrapT, r::TextureValue::ClampToEdge);
    stbi_image_free(data);

    if (pageId >= 0 && pageId < 8)
    {
        gFontPages[pageId] = tex;
        gBitmapFontPages[pageId] = tex;
        if (pageId + 1 > gFontPageCount)
            gFontPageCount = pageId + 1;
        if (pageId + 1 > gBitmapPageCount)
            gBitmapPageCount = pageId + 1;
    }
    if (pageId == 0)
    {
        gFontTex = tex;
        gBitmapAtlasWidth = w;
        gBitmapAtlasHeight = h;
    }

    atlasWidth = w;
    atlasHeight = h;
    printf("[FONT] Loaded atlas page id=%d tex=%u size=%dx%d\n", pageId, tex, w, h);
    return tex;
}

bool buildDynamicFontFamily()
{
    if (gDynamicFontBuilt) return gDynamicFontTex != 0;
    gDynamicFontBuilt = true;
    std::ifstream file("assets/font/DroidSans.ttf", std::ios::binary);
    if (!file) {
        printf("[FONT ERROR] dynamic font missing: assets/font/DroidSans.ttf\n");
        return false;
    }
    gDroidTtfBytes.assign(std::istreambuf_iterator<char>(file),
                          std::istreambuf_iterator<char>());
    if (gDroidTtfBytes.empty()) return false;
    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, gDroidTtfBytes.data(),
                        stbtt_GetFontOffsetForIndex(gDroidTtfBytes.data(), 0))) {
        printf("[FONT ERROR] DroidSans.ttf could not be parsed\n");
        return false;
    }
    constexpr int kPixelHeight = 64;
    const float scale = stbtt_ScaleForPixelHeight(&info, static_cast<float>(kPixelHeight));
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
    const float ascentPx = static_cast<float>(ascent) * scale;
    const float norm = 48.0f / static_cast<float>(kPixelHeight);
    std::vector<unsigned char> pixels(static_cast<std::size_t>(gDynamicAtlasW) *
                                      static_cast<std::size_t>(gDynamicAtlasH) * 4, 0);
    int penX = 1, penY = 1, rowH = 0;
    for (unsigned int cp = 32; cp <= 126; ++cp) {
        int advance = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&info, static_cast<int>(cp), &advance, &lsb);
        int bw = 0, bh = 0, xoff = 0, yoff = 0;
        unsigned char* bitmap = stbtt_GetCodepointBitmap(
            &info, scale, scale, static_cast<int>(cp), &bw, &bh, &xoff, &yoff);
        Glyph g{};
        g.id = static_cast<int>(cp);
        g.page = 0;
        g.w = static_cast<int>(std::lround(static_cast<float>(bw) * norm));
        g.h = static_cast<int>(std::lround(static_cast<float>(bh) * norm));
        g.xoffset = static_cast<int>(std::lround(static_cast<float>(xoff) * norm));
        g.yoffset = static_cast<int>(std::lround((ascentPx + static_cast<float>(yoff)) * norm));
        g.xadvance = static_cast<int>(std::lround(static_cast<float>(advance) * scale * norm));
        g.texW = gDynamicAtlasW;
        g.texH = gDynamicAtlasH;
        if (bw > 0 && bh > 0 && bitmap) {
            if (penX + bw + 1 > gDynamicAtlasW) {
                penX = 1;
                penY += rowH + 1;
                rowH = 0;
            }
            if (penY + bh + 1 > gDynamicAtlasH) {
                printf("[FONT ERROR] dynamic atlas overflow at codepoint %u\n", cp);
                stbtt_FreeBitmap(bitmap, nullptr);
                return false;
            }
            for (int row = 0; row < bh; ++row) {
                for (int col = 0; col < bw; ++col) {
                    const unsigned char alpha = bitmap[row * bw + col];
                    const std::size_t idx =
                        (static_cast<std::size_t>(penY + row) * gDynamicAtlasW +
                         static_cast<std::size_t>(penX + col)) * 4;
                    pixels[idx + 0] = 255;
                    pixels[idx + 1] = 255;
                    pixels[idx + 2] = 255;
                    pixels[idx + 3] = alpha;
                }
            }
            g.rawX = penX;
            g.rawY = penY;
            g.rawW = bw;
            g.rawH = bh;
            penX += bw + 1;
            rowH = std::max(rowH, bh);
        }
        stbtt_FreeBitmap(bitmap, nullptr);
        gDynamicGlyphs[cp] = g;
        gDynamicGlyphPresent[cp] = true;
    }
    std::uint32_t tex = mimita::game::genTexture();
    if (!tex) return false;
    namespace r = mimita::game::render;
    r::bindTexture(r::TextureTarget::Texture2D, tex);
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  gDynamicAtlasW, gDynamicAtlasH, 0, r::PixelFormat::RGBA,
                  r::PixelType::UnsignedByte, pixels.data());
    r::generateMipmap(r::TextureTarget::Texture2D);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::MinFilter, r::TextureValue::LinearMipmapLinear);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::MagFilter, r::TextureValue::Linear);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::WrapS, r::TextureValue::ClampToEdge);
    r::texParameteri(r::TextureTarget::Texture2D,
                     r::TextureParameter::WrapT, r::TextureValue::ClampToEdge);
    gDynamicFontTex = tex;
    printf("[FONT] Dynamic family droid-sans rasterized at %dpx, atlas %dx%d, tex=%u\n",
           kPixelHeight, gDynamicAtlasW, gDynamicAtlasH, tex);
    return true;
}

void fontInit()
{
    printf("[FONT] Loading bitmap font\n");

    bool glyphsOk = loadFontGlyphs("assets/font/noto-serif-cjk-tc-mimita-v1.fnt");
    bool atlasOk = gFontPageCount > 0 && gFontPages[0] != 0;
    if (!atlasOk || !glyphsOk)
        printf("[FONT WARNING] asset font failed; UI will use visible fallback text\n");
    gFontReady = atlasOk && glyphsOk;

    // we must have this stuff below
    // or else it just draws nothing
    namespace r = mimita::game::render;
    guiVAO = mimita::game::genVertexArray();
    guiVBO = mimita::game::genBuffer();

    r::bindVertexArray(guiVAO);
    r::bindBuffer(r::BufferTarget::Array, guiVBO);
    r::bufferData(r::BufferTarget::Array, guiVBO, nullptr,
                  sizeof(float) * 30, r::BufferUsage::Dynamic);

    r::vertexAttribPointer(0, 3, r::VertexType::Float, false,
                           5 * sizeof(float), 0);
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(1, 2, r::VertexType::Float, false,
                           5 * sizeof(float), 3 * sizeof(float));
    r::enableVertexAttribArray(1);

    printf("[FONT] VAO/VBO ready\n");
}
bool loadFontAtlas(const char* path)
{
    return loadFontAtlasPage(path, 0) != 0;
}

// testing new version mar 14 2026 with no std::ifstream
bool loadFontGlyphs(const char* path)
{
    printf("[FONT] Loading bitmap font descriptor\n");
    printf("[FONT] opening file: %s\n", path);

    FILE* f = fopen(path, "rb");
    if (!f)
    {
        printf("[FONT ERROR] Failed to parse .fnt: could not open file\n");
        return false;
    }

    gGlyphMap.clear();
    gKerning.clear();
    for (Glyph& glyph : gGlyphs)
        glyph = Glyph{};
    memset(gFontPages, 0, sizeof(gFontPages));
    gFontPageCount = 0;

    char line[1024];

    while (fgets(line, sizeof(line), f))
    {
        if (strncmp(line, "common ", 7) == 0)
        {
            fontLineHeight = readIntField(line, "lineHeight=", fontLineHeight);
            fontBase = readIntField(line, "base=", fontBase);
            atlasWidth = readIntField(line, "scaleW=", atlasWidth);
            atlasHeight = readIntField(line, "scaleH=", atlasHeight);
            printf("[FONT] common lineHeight=%d base=%d atlas=%dx%d\n", fontLineHeight, fontBase, atlasWidth, atlasHeight);
        }
        else if (strncmp(line, "page ", 5) == 0)
        {
            int id = readIntField(line, "id=", 0);
            char fileName[256];
            if (readQuotedField(line, "file=\"", fileName, sizeof(fileName)))
            {
                char atlasPath[512];
                snprintf(atlasPath, sizeof(atlasPath), "assets/font/%s", fileName);
                loadFontAtlasPage(atlasPath, id);
            }
        }
        else if (strncmp(line, "char ", 5) == 0)
        {
            Glyph g{};
            g.id = readIntField(line, "id=", 0);
            g.x = readIntField(line, "x=", 0);
            g.y = readIntField(line, "y=", 0);
            g.w = readIntField(line, "width=", 0);
            g.h = readIntField(line, "height=", 0);
            g.xoffset = readIntField(line, "xoffset=", 0);
            g.yoffset = readIntField(line, "yoffset=", 0);
            g.xadvance = readIntField(line, "xadvance=", 0);
            g.page = readIntField(line, "page=", 0);
            gGlyphMap[(unsigned int)g.id] = g;
            if (g.id >= 0 && g.id < 256)
                gGlyphs[g.id] = g;
        }
        else if (strncmp(line, "kerning ", 8) == 0)
        {
            unsigned int first = (unsigned int)readIntField(line, "first=", 0);
            unsigned int second = (unsigned int)readIntField(line, "second=", 0);
            int amount = readIntField(line, "amount=", 0);
            unsigned long long key = ((unsigned long long)first << 32) | second;
            gKerning[key] = amount;
        }
    }

    fclose(f);

    printf("[FONT] Loaded glyphs count=%zu kernings=%zu pages=%d\n", gGlyphMap.size(), gKerning.size(), gFontPageCount);
    return true;
}

bool fontReady()
{
    return gFontReady;
}

bool fontGetGlyph(unsigned int codepoint, Glyph& out)
{
    if (gActiveFontFamily == "droid-sans") {
        if (codepoint < 256 && gDynamicGlyphPresent[codepoint]) {
            out = gDynamicGlyphs[codepoint];
            return true;
        }
        return false;
    }
    auto it = gGlyphMap.find(codepoint);
    if (it == gGlyphMap.end())
    {
        static int missingPrints = 0;
        if (missingPrints < 20)
        {
            printf("[FONT] Missing glyph codepoint=%u\n", codepoint);
            missingPrints++;
        }
        return false;
    }
    out = it->second;
    return true;
}

int fontGetKerning(unsigned int first, unsigned int second)
{
    if (gActiveFontFamily == "droid-sans") return 0;
    unsigned long long key = ((unsigned long long)first << 32) | second;
    auto it = gKerning.find(key);
    if (it == gKerning.end())
        return 0;
    return it->second;
}

bool fontFamilySupported(const char* family)
{
    if (!family) return true;
    return std::strcmp(family, "default") == 0 ||
           std::strcmp(family, "noto-serif-cjk") == 0 ||
           std::strcmp(family, "droid-sans") == 0;
}

bool fontSetFamily(const char* family)
{
    const std::string requested = (family && *family) ? family : "default";
    if (!fontFamilySupported(requested.c_str())) return false;
    if (requested == "droid-sans") {
        if (!buildDynamicFontFamily()) return false;
        if (gActiveFontFamily != "droid-sans") {
            gFontPages[0] = gDynamicFontTex;
            gFontPages[1] = 0;
            gFontPageCount = 1;
            atlasWidth = gDynamicAtlasW;
            atlasHeight = gDynamicAtlasH;
            gActiveFontFamily = "droid-sans";
        }
        return true;
    }
    if (gActiveFontFamily != requested && gActiveFontFamily != "default") {
        // restore bitmap pages; "default" and "noto-serif-cjk" share the same atlas
        for (int i = 0; i < 8; ++i) gFontPages[i] = gBitmapFontPages[i];
        gFontPageCount = gBitmapPageCount;
        atlasWidth = gBitmapAtlasWidth;
        atlasHeight = gBitmapAtlasHeight;
    }
    gActiveFontFamily = requested;
    return true;
}

const char* fontActiveFamily()
{
    return gActiveFontFamily.c_str();
}

// this version breaks mar 14 2026? because of std:ifstream? idk 
// bool loadFontGlyphs(const char* path)
// {
//     printf("[FONT] reading glyphs... attempt 1\n");
//     printf("[FONT] opening file: %s\n", path);

//     std::ifstream f(path);

    
//     if(!f.is_open())
//     {
//         printf("[FONT] FAILED TO OPEN FILE is_open version\n");
//         return false;
//     }

//     if(!f)
//     {
//         printf("[FONT] failed to open fnt just f version \n");
//         return false;
//     }

//     std::string line;

//     printf("[FONT] reading glyphs... attempt 2 stdgetline \n");

//     while(std::getline(f,line))
//     {
//             if(line.find("char id=")==0)
//             {
//             Glyph g;
//             int id;

//             sscanf(
//                 line.c_str(),
//                 "char id=%d x=%d y=%d width=%d height=%d xoffset=%d yoffset=%d xadvance=%d",
//                 &id,&g.x,&g.y,&g.w,&g.h,&g.xoffset,&g.yoffset,&g.xadvance
//             );

//             if(id >= 0 && id < 256)
//             {
//                 gGlyphs[id] = g;
//             }        
//         }
//     }

//     printf("[FONT] glyphs loaded\n");

//     return true;
// }
