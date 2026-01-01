#include "libretro.h"
#include "LibretroUiContext.h"
#include "LibretroAudioContext.h"
#include "LibretroVFS.h"

#include <openrct2/Context.h>
#include <openrct2/OpenRCT2.h>
#include <openrct2/PlatformEnvironment.h>
#include <openrct2/audio/AudioContext.h>
#include <openrct2/config/Config.h>
#include <openrct2/core/File.h>
#include <openrct2/core/FileScanner.h>
#include <openrct2/core/Path.hpp>
#include <openrct2/core/Zip.h>
#include <openrct2/ui/UiContext.h>
#include <openrct2/drawing/IDrawingEngine.h>
#include <openrct2/drawing/Drawing.h>
#include <openrct2/scenes/Scene.h>
#include <openrct2/interface/Viewport.h>
#include <openrct2/interface/Window.h>

#include <openrct2-ui/UiContext.h>
#include <openrct2-ui/input/MouseInput.h>
#include <openrct2-ui/input/ShortcutIds.h>
#include <openrct2-ui/input/ShortcutManager.h>

#include <openrct2-libretro/input/InputManager.h>

#include <openrct2-libretro/KeyCodes.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

static retro_environment_t g_environment = nullptr;
static retro_video_refresh_t g_videoRefresh = nullptr;
static retro_audio_sample_t g_audioSample = nullptr;
static retro_audio_sample_batch_t g_audioSampleBatch = nullptr;
static retro_input_poll_t g_inputPoll = nullptr;
static retro_input_state_t g_inputState = nullptr;
static retro_hw_render_callback g_hwRender = {};

static retro_keyboard_callback g_keyboardCallback = {};
static uint16_t g_lastKeyModifiers = 0;

// Renderer mode: "software" or "opengl"
static bool g_useHardwareRendering = false;
static bool g_hwContextReady = false;

static bool g_audioTestTone = false;
static std::unique_ptr<OpenRCT2::IContext> g_context;
static OpenRCT2::Libretro::LibretroAudioMixer* g_audioMixer = nullptr;
static std::string g_systemDirectory;
static std::string g_saveDirectory;
static std::string g_contentPath;

static std::string TrimWhitespace(std::string s)
{
    auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

static bool EndsWithCaseInsensitive(std::string_view s, std::string_view suffix)
{
    if (suffix.size() > s.size())
        return false;
    const auto start = s.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); i++)
    {
        const unsigned char a = static_cast<unsigned char>(s[start + i]);
        const unsigned char b = static_cast<unsigned char>(suffix[i]);
        if (std::tolower(a) != std::tolower(b))
            return false;
    }
    return true;
}

static bool TryGetZipArchivePathFromContentPath(const std::string& contentPath, std::string& outZipPath)
{
    // RetroArch may pass archive entries as "path/to/archive.zip#path/inside/file.ext".
    // We want the archive path so we can treat it as a game-data zip.
    const auto hashPos = contentPath.find('#');
    if (hashPos == std::string::npos)
        return false;

    const std::string prefix = contentPath.substr(0, hashPos);
    if (EndsWithCaseInsensitive(prefix, ".zip"))
    {
        outZipPath = prefix;
        return true;
    }

    return false;
}

static bool ZipLooksLikeOpenRCT2GameData(const std::string& zipPath)
{
    try
    {
        auto zip = OpenRCT2::Zip::TryOpen(zipPath, ZipAccess::read);
        if (!zip)
            return false;

        const auto numFiles = zip->GetNumFiles();
        for (size_t i = 0; i < numFiles; i++)
        {
            auto name = zip->GetFileName(i);
            if (name.empty())
                continue;

            std::string lower = name;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

            if (lower == "openrct2/data/g1.dat" || lower == "openrct2/g1.dat" || lower == "data/g1.dat" || lower == "g1.dat")
                return true;
        }
    }
    catch (...)
    {
        return false;
    }

    return false;
}

static bool TryDetectExtractedGameDataPaths(const std::string& extractedRoot, std::string& outOpenRCT2DataPath, std::string& outRCT2DataPath)
{
    const auto exists = [](const std::string& p) { return OpenRCT2::Libretro::VFS::FileExists(p); };

    // 1) Expected layout: <root>/openrct2/data/g1.dat
    {
        const std::string openrct2Root = extractedRoot + "/openrct2";
        if (exists(openrct2Root + "/data/g1.dat") || exists(openrct2Root + "/g1.dat"))
        {
            outOpenRCT2DataPath = openrct2Root;
            const std::string rct2Root = openrct2Root + "/RCT";
            if (OpenRCT2::Libretro::VFS::DirectoryExists(rct2Root))
            {
                outRCT2DataPath = rct2Root;
            }
            return true;
        }
    }

    // 2) Common alt: <root>/OpenRCT2/data/g1.dat (capitalised folder)
    {
        const std::string openrct2Root = extractedRoot + "/OpenRCT2";
        if (exists(openrct2Root + "/data/g1.dat") || exists(openrct2Root + "/g1.dat"))
        {
            outOpenRCT2DataPath = openrct2Root;
            const std::string rct2Root = openrct2Root + "/RCT";
            if (OpenRCT2::Libretro::VFS::DirectoryExists(rct2Root))
            {
                outRCT2DataPath = rct2Root;
            }
            return true;
        }
    }

    // 3) Root layout: <root>/data/g1.dat and <root>/RCT/...
    if (exists(extractedRoot + "/data/g1.dat") || exists(extractedRoot + "/g1.dat"))
    {
        outOpenRCT2DataPath = extractedRoot;
        const std::string rct2Root = extractedRoot + "/RCT";
        if (OpenRCT2::Libretro::VFS::DirectoryExists(rct2Root))
        {
            outRCT2DataPath = rct2Root;
        }
        return true;
    }

    // 4) One extra nesting level: <root>/<something>/data/g1.dat
    {
        const auto subDirs = OpenRCT2::Libretro::VFS::GetDirectories(extractedRoot);
        for (const auto& d : subDirs)
        {
            const std::string candidate = extractedRoot + "/" + d;
            if (exists(candidate + "/data/g1.dat") || exists(candidate + "/g1.dat"))
            {
                outOpenRCT2DataPath = candidate;
                const std::string rct2Root = candidate + "/RCT";
                if (OpenRCT2::Libretro::VFS::DirectoryExists(rct2Root))
                {
                    outRCT2DataPath = rct2Root;
                }
                return true;
            }

            const std::string candidate2 = candidate + "/openrct2";
            if (exists(candidate2 + "/data/g1.dat") || exists(candidate2 + "/g1.dat"))
            {
                outOpenRCT2DataPath = candidate2;
                const std::string rct2Root = candidate2 + "/RCT";
                if (OpenRCT2::Libretro::VFS::DirectoryExists(rct2Root))
                {
                    outRCT2DataPath = rct2Root;
                }
                return true;
            }
        }
    }

    return false;
}

static std::string GetZipCacheRoot()
{
    const std::string base = g_saveDirectory.empty() ? std::string(".") : g_saveDirectory;
    return base + "/zipcache";
}

static std::string GetZipCacheId(const std::string& zipPath)
{
    const auto lastModified = OpenRCT2::Libretro::VFS::GetFileLastModified(zipPath);
    const auto size = OpenRCT2::Libretro::VFS::GetFileSize(zipPath);
    const std::string key = zipPath + "|" + std::to_string(lastModified) + "|" + std::to_string(size);
    const size_t h = std::hash<std::string>{}(key);
    std::ostringstream oss;
    oss << std::hex << h;
    return oss.str();
}

static bool EnsureExtractedZipGameData(const std::string& zipPath, std::string& outExtractRoot)
{
    try
    {
        const std::string cacheRoot = GetZipCacheRoot();
        OpenRCT2::Libretro::VFS::MakeDirectory(cacheRoot);

        const std::string cacheId = GetZipCacheId(zipPath);
        outExtractRoot = cacheRoot + "/" + cacheId;
        const std::string stampPath = outExtractRoot + "/.stamp";

        if (OpenRCT2::Libretro::VFS::FileExists(stampPath))
        {
            std::string detectedOpen;
            std::string detectedRCT2;
            if (TryDetectExtractedGameDataPaths(outExtractRoot, detectedOpen, detectedRCT2))
            {
                return true;
            }

            // Old or invalid cache: drop stamp and re-extract.
            OpenRCT2::Libretro::VFS::RemoveFile(stampPath);
        }

        OpenRCT2::Libretro::VFS::MakeDirectory(outExtractRoot);

        auto zip = OpenRCT2::Zip::Open(zipPath, ZipAccess::read);
        const auto numFiles = zip->GetNumFiles();

        for (size_t i = 0; i < numFiles; i++)
        {
            const auto name = zip->GetFileName(i);
            if (name.empty())
                continue;

            // libzip uses '/' separators in zip entries.
            if (!name.empty() && name.back() == '/')
                continue;

            // Basic traversal hardening.
            if (!name.empty() && (name.front() == '/' || name.front() == '\\'))
                continue;
            if (name.find("..") != std::string::npos)
                continue;

            const std::string outPath = outExtractRoot + "/" + name;
            // Extract directory path
            size_t lastSlash = name.find_last_of('/');
            if (lastSlash != std::string::npos)
            {
                std::string outDir = outExtractRoot + "/" + name.substr(0, lastSlash);
                OpenRCT2::Libretro::VFS::MakeDirectory(outDir);
            }

            auto stream = zip->GetFileStream(name);
            if (!stream)
                continue;

            std::ofstream out(outPath, std::ios::binary);
            if (!out.is_open())
            {
                continue;
            }

            std::array<uint8_t, 64 * 1024> buffer;
            uint64_t remaining = stream->GetLength();
            while (remaining > 0)
            {
                const uint64_t toRead = std::min<uint64_t>(remaining, buffer.size());
                const uint64_t got = stream->TryRead(buffer.data(), toRead);
                if (got == 0)
                    break;
                out.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(got));
                remaining -= got;
            }
        }

        // Validate we extracted something usable before stamping.
        std::string detectedOpen;
        std::string detectedRCT2;
        if (!TryDetectExtractedGameDataPaths(outExtractRoot, detectedOpen, detectedRCT2))
        {
            return false;
        }

        {
            std::ofstream stamp(stampPath, std::ios::binary);
            if (stamp.is_open())
            {
                stamp << zipPath;
            }
        }

        return true;
    }
    catch (...)
    {
        return false;
    }
}

static bool ParseOpenRCT2InstallDescriptor(
    const std::string& descriptorPath, std::string& outOpenRCT2DataPath, std::string& outRCT2DataPath,
    std::string& outUserDataPath)
{
    std::ifstream f(descriptorPath);
    if (!f.is_open())
    {
        return false;
    }

    std::string line;
    while (std::getline(f, line))
    {
        line = TrimWhitespace(line);
        if (line.empty())
            continue;
        if (line[0] == '#' || line[0] == ';')
            continue;

        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;

        std::string key = TrimWhitespace(line.substr(0, eq));
        std::string value = TrimWhitespace(line.substr(eq + 1));

        if (value.size() >= 2 && ((value.front() == '"' && value.back() == '"') || (value.front() == '\'' && value.back() == '\'')))
        {
            value = value.substr(1, value.size() - 2);
        }

        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (key == "openrct2_data_path")
        {
            outOpenRCT2DataPath = value;
        }
        else if (key == "rct2_data_path")
        {
            outRCT2DataPath = value;
        }
        else if (key == "user_data_path")
        {
            outUserDataPath = value;
        }
    }

    return true;
}

static constexpr int kBaseWidth = 1920;
static constexpr int kBaseHeight = 1080;

static int32_t g_videoWidth = kBaseWidth;
static int32_t g_videoHeight = kBaseHeight;
static int32_t g_lastCursorX = kBaseWidth / 2;
static int32_t g_lastCursorY = kBaseHeight / 2;

static void updateLibretroGeometry(int32_t width, int32_t height)
{
    if (width <= 0 || height <= 0)
        return;

    if (g_environment)
    {
        retro_game_geometry geom{};
        geom.base_width = static_cast<unsigned>(width);
        geom.base_height = static_cast<unsigned>(height);
        geom.max_width = 3840;
        geom.max_height = 2160;
        geom.aspect_ratio = static_cast<float>(width) / static_cast<float>(height);
        g_environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geom);
    }
}

static void checkAudioOptions()
{
    if (!g_environment)
        return;

    retro_variable var{ "openrct2_audio_test_tone", nullptr };

    static bool lastAvailable = false;
    static bool lastEnabled = false;

    const bool available = (g_environment(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value);
    const bool enabled = (available && strcmp(var.value, "enabled") == 0);
    g_audioTestTone = enabled;

    lastAvailable = available;
    lastEnabled = enabled;
}

static void applyRequestedResize(OpenRCT2::Libretro::LibretroUiContext* ui)
{
    if (ui == nullptr)
        return;

    // Since libretro has no OS window, treat OpenRCT2 display settings as the desired output size.
    // Be defensive: config values can be unset (-1) which would otherwise collapse to 1x1.
    int32_t baseW = g_videoWidth;
    int32_t baseH = g_videoHeight;
    {
        const auto& cfg = OpenRCT2::Config::Get().general;
        if (cfg.fullscreenWidth > 0 && cfg.fullscreenHeight > 0)
        {
            baseW = cfg.fullscreenWidth;
            baseH = cfg.fullscreenHeight;
        }
        else if (cfg.windowWidth > 0 && cfg.windowHeight > 0)
        {
            baseW = cfg.windowWidth;
            baseH = cfg.windowHeight;
        }

        if (baseW < 64 || baseH < 64)
        {
            baseW = kBaseWidth;
            baseH = kBaseHeight;
        }

        float scale = cfg.windowScale;
        if (!std::isfinite(scale) || scale <= 0.0f)
        {
            scale = 1.0f;
        }

        baseW = static_cast<int32_t>(std::lround(baseW * scale));
        baseH = static_cast<int32_t>(std::lround(baseH * scale));
    }

    int32_t desiredW = std::clamp(baseW, 64, 3840);
    int32_t desiredH = std::clamp(baseH, 64, 2160);

    if (desiredW == g_videoWidth && desiredH == g_videoHeight)
        return;

    g_videoWidth = desiredW;
    g_videoHeight = desiredH;

    ui->SetScreenSize(g_videoWidth, g_videoHeight);

    if (g_context)
    {
        auto* drawingEngine = g_context->GetDrawingEngine();
        if (drawingEngine)
        {
            drawingEngine->Resize(static_cast<uint32_t>(g_videoWidth), static_cast<uint32_t>(g_videoHeight));
        }
    }

    OpenRCT2::WindowResizeGui(g_videoWidth, g_videoHeight);
    ::GfxInvalidateScreen();
    updateLibretroGeometry(g_videoWidth, g_videoHeight);
}

// OpenGL function pointers (loaded via get_proc_address)
typedef void (*PFNGLCLEARCOLORPROC)(float, float, float, float);
typedef void (*PFNGLCLEARPROC)(unsigned int);
typedef void (*PFNGLVIEWPORTPROC)(int, int, int, int);
typedef void (*PFNGLBINDFRAMEBUFFERPROC)(unsigned int, unsigned int);
typedef void (*PFNGLGENTEXTURESPROC)(int, unsigned int*);
typedef void (*PFNGLDELETETEXTURESPROC)(int, const unsigned int*);
typedef void (*PFNGLBINDTEXTUREPROC)(unsigned int, unsigned int);
typedef void (*PFNGLTEXIMAGE2DPROC)(unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void*);
typedef void (*PFNGLTEXSUBIMAGE2DPROC)(unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void*);
typedef void (*PFNGLTEXPARAMETERIPROC)(unsigned int, unsigned int, int);
typedef void (*PFNGLENABLEPROC)(unsigned int);
typedef void (*PFNGLDISABLEPROC)(unsigned int);
typedef void (*PFNGLBLENDFUNCPROC)(unsigned int, unsigned int);
typedef unsigned int (*PFNGLCREATESHADERPROC)(unsigned int);
typedef void (*PFNGLSHADERSOURCEPROC)(unsigned int, int, const char**, const int*);
typedef void (*PFNGLCOMPILESHADERPROC)(unsigned int);
typedef unsigned int (*PFNGLCREATEPROGRAMPROC)(void);
typedef void (*PFNGLATTACHSHADERPROC)(unsigned int, unsigned int);
typedef void (*PFNGLLINKPROGRAMPROC)(unsigned int);
typedef void (*PFNGLUSEPROGRAMPROC)(unsigned int);
typedef void (*PFNGLDELETESHADERPROC)(unsigned int);
typedef void (*PFNGLDELETEPROGRAMPROC)(unsigned int);
typedef int (*PFNGLGETUNIFORMLOCATIONPROC)(unsigned int, const char*);
typedef void (*PFNGLUNIFORM1IPROC)(int, int);
typedef void (*PFNGLGENVERTEXARRAYSPROC)(int, unsigned int*);
typedef void (*PFNGLDELETEVERTEXARRAYSPROC)(int, const unsigned int*);
typedef void (*PFNGLBINDVERTEXARRAYPROC)(unsigned int);
typedef void (*PFNGLGENBUFFERSPROC)(int, unsigned int*);
typedef void (*PFNGLDELETEBUFFERSPROC)(int, const unsigned int*);
typedef void (*PFNGLBINDBUFFERPROC)(unsigned int, unsigned int);
typedef void (*PFNGLBUFFERDATAPROC)(unsigned int, ptrdiff_t, const void*, unsigned int);
typedef void (*PFNGLENABLEVERTEXATTRIBARRAYPROC)(unsigned int);
typedef void (*PFNGLVERTEXATTRIBPOINTERPROC)(unsigned int, int, unsigned int, unsigned char, int, const void*);
typedef void (*PFNGLDRAWARRAYSPROC)(unsigned int, int, int);
typedef void (*PFNGLGETSHADERIVPROC)(unsigned int, unsigned int, int*);
typedef void (*PFNGLGETSHADERINFOLOGPROC)(unsigned int, int, int*, char*);
typedef void (*PFNGLGETPROGRAMIVPROC)(unsigned int, unsigned int, int*);
typedef void (*PFNGLGETPROGRAMINFOLOGPROC)(unsigned int, int, int*, char*);
typedef void (*PFNGLACTIVETEXTUREPROC)(unsigned int);

static PFNGLCLEARCOLORPROC glClearColor_ptr = nullptr;
static PFNGLCLEARPROC glClear_ptr = nullptr;
static PFNGLVIEWPORTPROC glViewport_ptr = nullptr;
static PFNGLBINDFRAMEBUFFERPROC glBindFramebuffer_ptr = nullptr;
static PFNGLGENTEXTURESPROC glGenTextures_ptr = nullptr;
static PFNGLDELETETEXTURESPROC glDeleteTextures_ptr = nullptr;
static PFNGLBINDTEXTUREPROC glBindTexture_ptr = nullptr;
static PFNGLTEXIMAGE2DPROC glTexImage2D_ptr = nullptr;
static PFNGLTEXSUBIMAGE2DPROC glTexSubImage2D_ptr = nullptr;
static PFNGLTEXPARAMETERIPROC glTexParameteri_ptr = nullptr;
static PFNGLENABLEPROC glEnable_ptr = nullptr;
static PFNGLDISABLEPROC glDisable_ptr = nullptr;
static PFNGLBLENDFUNCPROC glBlendFunc_ptr = nullptr;
static PFNGLCREATESHADERPROC glCreateShader_ptr = nullptr;
static PFNGLSHADERSOURCEPROC glShaderSource_ptr = nullptr;
static PFNGLCOMPILESHADERPROC glCompileShader_ptr = nullptr;
static PFNGLCREATEPROGRAMPROC glCreateProgram_ptr = nullptr;
static PFNGLATTACHSHADERPROC glAttachShader_ptr = nullptr;
static PFNGLLINKPROGRAMPROC glLinkProgram_ptr = nullptr;
static PFNGLUSEPROGRAMPROC glUseProgram_ptr = nullptr;
static PFNGLDELETESHADERPROC glDeleteShader_ptr = nullptr;
static PFNGLDELETEPROGRAMPROC glDeleteProgram_ptr = nullptr;
static PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocation_ptr = nullptr;
static PFNGLUNIFORM1IPROC glUniform1i_ptr = nullptr;
static PFNGLGENVERTEXARRAYSPROC glGenVertexArrays_ptr = nullptr;
static PFNGLDELETEVERTEXARRAYSPROC glDeleteVertexArrays_ptr = nullptr;
static PFNGLBINDVERTEXARRAYPROC glBindVertexArray_ptr = nullptr;
static PFNGLGENBUFFERSPROC glGenBuffers_ptr = nullptr;
static PFNGLDELETEBUFFERSPROC glDeleteBuffers_ptr = nullptr;
static PFNGLBINDBUFFERPROC glBindBuffer_ptr = nullptr;
static PFNGLBUFFERDATAPROC glBufferData_ptr = nullptr;
static PFNGLENABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArray_ptr = nullptr;
static PFNGLVERTEXATTRIBPOINTERPROC glVertexAttribPointer_ptr = nullptr;
static PFNGLDRAWARRAYSPROC glDrawArrays_ptr = nullptr;
static PFNGLGETSHADERIVPROC glGetShaderiv_ptr = nullptr;
static PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog_ptr = nullptr;
static PFNGLGETPROGRAMIVPROC glGetProgramiv_ptr = nullptr;
static PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog_ptr = nullptr;
static PFNGLACTIVETEXTUREPROC glActiveTexture_ptr = nullptr;

static bool g_glInitialized = false;
static unsigned int g_glTexture = 0;
static unsigned int g_glProgram = 0;
static unsigned int g_glVAO = 0;
static unsigned int g_glVBO = 0;
static int g_glTextureWidth = 0;
static int g_glTextureHeight = 0;

// GL constants
#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TRIANGLES 0x0004
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_RGBA 0x1908
#define GL_BGRA 0x80E1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_INT_8_8_8_8_REV 0x8367
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_BLEND 0x0BE2
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DEPTH_TEST 0x0B71
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_FLOAT 0x1406
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40

// Shader source code
static const char* g_vertexShaderSource = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;
out vec2 TexCoord;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    TexCoord = aTexCoord;
}
)";

static const char* g_fragmentShaderSource = R"(
#version 330 core
in vec2 TexCoord;
out vec4 FragColor;
uniform sampler2D uTexture;
void main() {
    FragColor = texture(uTexture, TexCoord);
}
)";

static void destroyGLResources()
{
    if (g_glTexture != 0 && glDeleteTextures_ptr)
    {
        glDeleteTextures_ptr(1, &g_glTexture);
        g_glTexture = 0;
    }
    if (g_glVBO != 0 && glDeleteBuffers_ptr)
    {
        glDeleteBuffers_ptr(1, &g_glVBO);
        g_glVBO = 0;
    }
    if (g_glVAO != 0 && glDeleteVertexArrays_ptr)
    {
        glDeleteVertexArrays_ptr(1, &g_glVAO);
        g_glVAO = 0;
    }
    if (g_glProgram != 0 && glDeleteProgram_ptr)
    {
        glDeleteProgram_ptr(g_glProgram);
        g_glProgram = 0;
    }
    g_glTextureWidth = 0;
    g_glTextureHeight = 0;
}

static bool initGLResources()
{
    if (!g_glInitialized)
        return false;

    // Create shader program
    unsigned int vertexShader = glCreateShader_ptr(GL_VERTEX_SHADER);
    glShaderSource_ptr(vertexShader, 1, &g_vertexShaderSource, nullptr);
    glCompileShader_ptr(vertexShader);

    int success = 0;
    glGetShaderiv_ptr(vertexShader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        return false;
    }

    unsigned int fragmentShader = glCreateShader_ptr(GL_FRAGMENT_SHADER);
    glShaderSource_ptr(fragmentShader, 1, &g_fragmentShaderSource, nullptr);
    glCompileShader_ptr(fragmentShader);

    glGetShaderiv_ptr(fragmentShader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        glDeleteShader_ptr(vertexShader);
        return false;
    }

    g_glProgram = glCreateProgram_ptr();
    glAttachShader_ptr(g_glProgram, vertexShader);
    glAttachShader_ptr(g_glProgram, fragmentShader);
    glLinkProgram_ptr(g_glProgram);

    glGetProgramiv_ptr(g_glProgram, GL_LINK_STATUS, &success);
    if (!success)
    {
        glDeleteShader_ptr(vertexShader);
        glDeleteShader_ptr(fragmentShader);
        return false;
    }

    glDeleteShader_ptr(vertexShader);
    glDeleteShader_ptr(fragmentShader);

    // Create VAO and VBO for fullscreen quad
    // Vertices: position (x, y), texcoord (u, v)
    // Note: bottom_left_origin may affect texcoord orientation
    float vertices[] = {
        // Position    // TexCoord
        -1.0f,  1.0f,  0.0f, 0.0f,  // top-left
        -1.0f, -1.0f,  0.0f, 1.0f,  // bottom-left
         1.0f, -1.0f,  1.0f, 1.0f,  // bottom-right

        -1.0f,  1.0f,  0.0f, 0.0f,  // top-left
         1.0f, -1.0f,  1.0f, 1.0f,  // bottom-right
         1.0f,  1.0f,  1.0f, 0.0f,  // top-right
    };

    glGenVertexArrays_ptr(1, &g_glVAO);
    glGenBuffers_ptr(1, &g_glVBO);

    glBindVertexArray_ptr(g_glVAO);
    glBindBuffer_ptr(GL_ARRAY_BUFFER, g_glVBO);
    glBufferData_ptr(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // Position attribute
    glEnableVertexAttribArray_ptr(0);
    glVertexAttribPointer_ptr(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    // TexCoord attribute
    glEnableVertexAttribArray_ptr(1);
    glVertexAttribPointer_ptr(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    glBindBuffer_ptr(GL_ARRAY_BUFFER, 0);
    glBindVertexArray_ptr(0);

    // Create texture
    glGenTextures_ptr(1, &g_glTexture);
    glBindTexture_ptr(GL_TEXTURE_2D, g_glTexture);
    glTexParameteri_ptr(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri_ptr(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri_ptr(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri_ptr(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture_ptr(GL_TEXTURE_2D, 0);

    return true;
}

// Hardware rendering callbacks
static void hw_context_reset()
{
    if (!g_hwRender.get_proc_address)
    {
        g_hwContextReady = false;
        return;
    }

    auto loadProc = g_hwRender.get_proc_address;

    glClearColor_ptr = (PFNGLCLEARCOLORPROC)loadProc("glClearColor");
    glClear_ptr = (PFNGLCLEARPROC)loadProc("glClear");
    glViewport_ptr = (PFNGLVIEWPORTPROC)loadProc("glViewport");
    glBindFramebuffer_ptr = (PFNGLBINDFRAMEBUFFERPROC)loadProc("glBindFramebuffer");
    glGenTextures_ptr = (PFNGLGENTEXTURESPROC)loadProc("glGenTextures");
    glDeleteTextures_ptr = (PFNGLDELETETEXTURESPROC)loadProc("glDeleteTextures");
    glBindTexture_ptr = (PFNGLBINDTEXTUREPROC)loadProc("glBindTexture");
    glTexImage2D_ptr = (PFNGLTEXIMAGE2DPROC)loadProc("glTexImage2D");
    glTexSubImage2D_ptr = (PFNGLTEXSUBIMAGE2DPROC)loadProc("glTexSubImage2D");
    glTexParameteri_ptr = (PFNGLTEXPARAMETERIPROC)loadProc("glTexParameteri");
    glEnable_ptr = (PFNGLENABLEPROC)loadProc("glEnable");
    glDisable_ptr = (PFNGLDISABLEPROC)loadProc("glDisable");
    glBlendFunc_ptr = (PFNGLBLENDFUNCPROC)loadProc("glBlendFunc");
    glCreateShader_ptr = (PFNGLCREATESHADERPROC)loadProc("glCreateShader");
    glShaderSource_ptr = (PFNGLSHADERSOURCEPROC)loadProc("glShaderSource");
    glCompileShader_ptr = (PFNGLCOMPILESHADERPROC)loadProc("glCompileShader");
    glCreateProgram_ptr = (PFNGLCREATEPROGRAMPROC)loadProc("glCreateProgram");
    glAttachShader_ptr = (PFNGLATTACHSHADERPROC)loadProc("glAttachShader");
    glLinkProgram_ptr = (PFNGLLINKPROGRAMPROC)loadProc("glLinkProgram");
    glUseProgram_ptr = (PFNGLUSEPROGRAMPROC)loadProc("glUseProgram");
    glDeleteShader_ptr = (PFNGLDELETESHADERPROC)loadProc("glDeleteShader");
    glDeleteProgram_ptr = (PFNGLDELETEPROGRAMPROC)loadProc("glDeleteProgram");
    glGetUniformLocation_ptr = (PFNGLGETUNIFORMLOCATIONPROC)loadProc("glGetUniformLocation");
    glUniform1i_ptr = (PFNGLUNIFORM1IPROC)loadProc("glUniform1i");
    glGenVertexArrays_ptr = (PFNGLGENVERTEXARRAYSPROC)loadProc("glGenVertexArrays");
    glDeleteVertexArrays_ptr = (PFNGLDELETEVERTEXARRAYSPROC)loadProc("glDeleteVertexArrays");
    glBindVertexArray_ptr = (PFNGLBINDVERTEXARRAYPROC)loadProc("glBindVertexArray");
    glGenBuffers_ptr = (PFNGLGENBUFFERSPROC)loadProc("glGenBuffers");
    glDeleteBuffers_ptr = (PFNGLDELETEBUFFERSPROC)loadProc("glDeleteBuffers");
    glBindBuffer_ptr = (PFNGLBINDBUFFERPROC)loadProc("glBindBuffer");
    glBufferData_ptr = (PFNGLBUFFERDATAPROC)loadProc("glBufferData");
    glEnableVertexAttribArray_ptr = (PFNGLENABLEVERTEXATTRIBARRAYPROC)loadProc("glEnableVertexAttribArray");
    glVertexAttribPointer_ptr = (PFNGLVERTEXATTRIBPOINTERPROC)loadProc("glVertexAttribPointer");
    glDrawArrays_ptr = (PFNGLDRAWARRAYSPROC)loadProc("glDrawArrays");
    glGetShaderiv_ptr = (PFNGLGETSHADERIVPROC)loadProc("glGetShaderiv");
    glGetShaderInfoLog_ptr = (PFNGLGETSHADERINFOLOGPROC)loadProc("glGetShaderInfoLog");
    glGetProgramiv_ptr = (PFNGLGETPROGRAMIVPROC)loadProc("glGetProgramiv");
    glGetProgramInfoLog_ptr = (PFNGLGETPROGRAMINFOLOGPROC)loadProc("glGetProgramInfoLog");
    glActiveTexture_ptr = (PFNGLACTIVETEXTUREPROC)loadProc("glActiveTexture");

    // Check essential functions
    g_glInitialized = (glClearColor_ptr && glClear_ptr && glViewport_ptr && glBindFramebuffer_ptr &&
                       glGenTextures_ptr && glBindTexture_ptr && glTexImage2D_ptr && glTexSubImage2D_ptr &&
                       glCreateShader_ptr && glShaderSource_ptr && glCompileShader_ptr &&
                       glCreateProgram_ptr && glLinkProgram_ptr && glUseProgram_ptr &&
                       glGenVertexArrays_ptr && glBindVertexArray_ptr && glGenBuffers_ptr &&
                       glBindBuffer_ptr && glBufferData_ptr && glDrawArrays_ptr);

    if (g_glInitialized)
    {
        g_hwContextReady = initGLResources();
    }
}

static void hw_context_destroy()
{
    destroyGLResources();

    g_glInitialized = false;
    g_hwContextReady = false;

    glClearColor_ptr = nullptr;
    glClear_ptr = nullptr;
    glViewport_ptr = nullptr;
    glBindFramebuffer_ptr = nullptr;
    glGenTextures_ptr = nullptr;
    glDeleteTextures_ptr = nullptr;
    glBindTexture_ptr = nullptr;
    glTexImage2D_ptr = nullptr;
    glTexSubImage2D_ptr = nullptr;
    glTexParameteri_ptr = nullptr;
    glEnable_ptr = nullptr;
    glDisable_ptr = nullptr;
    glBlendFunc_ptr = nullptr;
    glCreateShader_ptr = nullptr;
    glShaderSource_ptr = nullptr;
    glCompileShader_ptr = nullptr;
    glCreateProgram_ptr = nullptr;
    glAttachShader_ptr = nullptr;
    glLinkProgram_ptr = nullptr;
    glUseProgram_ptr = nullptr;
    glDeleteShader_ptr = nullptr;
    glDeleteProgram_ptr = nullptr;
    glGetUniformLocation_ptr = nullptr;
    glUniform1i_ptr = nullptr;
    glGenVertexArrays_ptr = nullptr;
    glDeleteVertexArrays_ptr = nullptr;
    glBindVertexArray_ptr = nullptr;
    glGenBuffers_ptr = nullptr;
    glDeleteBuffers_ptr = nullptr;
    glBindBuffer_ptr = nullptr;
    glBufferData_ptr = nullptr;
    glEnableVertexAttribArray_ptr = nullptr;
    glVertexAttribPointer_ptr = nullptr;
    glDrawArrays_ptr = nullptr;
    glGetShaderiv_ptr = nullptr;
    glGetShaderInfoLog_ptr = nullptr;
    glGetProgramiv_ptr = nullptr;
    glGetProgramInfoLog_ptr = nullptr;
    glActiveTexture_ptr = nullptr;
}

extern "C" {

static bool g_hwRenderInitialized = false;

static void retro_keyboard_event(bool down, unsigned keycode, uint32_t character, uint16_t key_modifiers);

// Core options (RETRO_ENVIRONMENT_SET_VARIABLES expects retro_variable strings)
static const struct retro_variable g_coreVariables[] = {
    { "openrct2_renderer", "Video Renderer; software|opengl" },
    { "openrct2_audio_test_tone", "Audio Test Tone; enabled|disabled" },
    { nullptr, nullptr },
};

static void checkRendererOption()
{
    if (!g_environment)
        return;

    struct retro_variable var = { "openrct2_renderer", nullptr };
    if (g_environment(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value)
    {
        g_useHardwareRendering = (strcmp(var.value, "opengl") == 0);
    }
}

RETRO_API void retro_set_environment(retro_environment_t cb)
{
    g_environment = cb;

    // Set core options
    if (cb)
    {
        cb(RETRO_ENVIRONMENT_SET_VARIABLES, (void*)g_coreVariables);
    }

    // Check renderer option early to determine if we need HW context
    checkRendererOption();
    checkAudioOptions();

    unsigned pixelFormat = RETRO_PIXEL_FORMAT_XRGB8888;
    if (cb)
    {
        cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &pixelFormat);
    }

    // Allow running without content (boots to title screen)
    bool supportNoGame = true;
    if (cb)
    {
        cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &supportNoGame);
    }

    // Set up hardware rendering if OpenGL is selected
    if (g_useHardwareRendering)
    {
        std::memset(&g_hwRender, 0, sizeof(g_hwRender));
        g_hwRender.context_type = RETRO_HW_CONTEXT_OPENGL_CORE;
        g_hwRender.version_major = 3;
        g_hwRender.version_minor = 3;
        g_hwRender.context_reset = hw_context_reset;
        g_hwRender.context_destroy = hw_context_destroy;
        g_hwRender.depth = false;
        g_hwRender.stencil = false;
        g_hwRender.bottom_left_origin = true;
        g_hwRender.cache_context = false;
        g_hwRender.debug_context = false;

        if (cb && cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &g_hwRender))
        {
            g_hwRenderInitialized = true;
        }
        else
        {
            g_useHardwareRendering = false;
        }
    }

    // Register keyboard callback so we can get proper key up/down events
    if (cb)
    {
        g_keyboardCallback.callback = retro_keyboard_event;
        cb(RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK, &g_keyboardCallback);
    }
}

static uint32_t translate_retro_key(unsigned keycode)
{
    // Use our KeyCodes.h translation function
    return OpenRCT2::Libretro::TranslateRetroKey(keycode);
}

static uint32_t translate_retro_mods(uint16_t mods)
{
    // Use our KeyCodes.h translation function
    return OpenRCT2::Libretro::TranslateRetroModifiers(mods);
}

static uint8_t translate_retro_mods_to_input_manager(uint16_t mods)
{
    using OpenRCT2::Ui::ModifierKey;
    uint8_t out = static_cast<uint8_t>(ModifierKey::none);
    if (mods & RETROKMOD_SHIFT)
        out |= static_cast<uint8_t>(ModifierKey::shift);
    if (mods & RETROKMOD_CTRL)
        out |= static_cast<uint8_t>(ModifierKey::ctrl);
    if (mods & RETROKMOD_ALT)
        out |= static_cast<uint8_t>(ModifierKey::alt);
    if (mods & RETROKMOD_META)
        out |= static_cast<uint8_t>(ModifierKey::cmd);
    return out;
}

static void retro_keyboard_event(bool down, unsigned keycode, uint32_t character, uint16_t key_modifiers)
{
    g_lastKeyModifiers = key_modifiers;

    auto* ui = OpenRCT2::Libretro::GetLibretroUiContext();
    if (ui == nullptr)
        return;

    const auto key = translate_retro_key(keycode);
    ui->SetKeyState(static_cast<uint16_t>(key), down);

    // Feed shortcut system
    {
        OpenRCT2::Ui::InputEvent ie;
        ie.deviceKind = OpenRCT2::Ui::InputDeviceKind::keyboard;
        ie.modifiers = translate_retro_mods(key_modifiers);
        ie.button = key;
        ie.state = down ? OpenRCT2::Ui::InputEventState::down : OpenRCT2::Ui::InputEventState::release;
        OpenRCT2::Ui::GetInputManager().queueInputEvent(std::move(ie));
    }

    // Basic text input for ASCII (used by textbox/chat/console)
    if (down && character != 0)
    {
        if (character == 8)
        {
            ui->SubmitBackspace();
        }
        else if (character >= 32 && character <= 126)
        {
            ui->SubmitTextChar(static_cast<char>(character));
        }
    }
    else if (down && key == SDLK_BACKSPACE)
    {
        ui->SubmitBackspace();
    }
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t cb) { g_videoRefresh = cb; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t cb)
{
    g_audioSample = cb;
}

RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb)
{
    g_audioSampleBatch = cb;
}
RETRO_API void retro_set_input_poll(retro_input_poll_t cb) { g_inputPoll = cb; }
RETRO_API void retro_set_input_state(retro_input_state_t cb) { g_inputState = cb; }

RETRO_API void retro_init()
{
    OpenRCT2::Libretro::VFS::Initialize(g_environment);

    const char* systemDir = nullptr;
    if (g_environment && g_environment(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &systemDir) && systemDir)
    {
        g_systemDirectory = systemDir;
    }

    const char* saveDir = nullptr;
    if (g_environment && g_environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &saveDir) && saveDir)
    {
        g_saveDirectory = saveDir;
    }

}

RETRO_API void retro_deinit()
{
    g_context.reset();

    // Shutdown VFS system
    OpenRCT2::Libretro::VFS::Shutdown();
}

RETRO_API unsigned retro_api_version() { return RETRO_API_VERSION; }

RETRO_API void retro_get_system_info(struct retro_system_info* info)
{
    std::memset(info, 0, sizeof(*info));
    info->library_name = "OpenRCT2";
    info->library_version = "dev";
    info->need_fullpath = true;
    info->valid_extensions = "sc6|sv6|park|openrct2|zip";
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info* info)
{
    std::memset(info, 0, sizeof(*info));
    info->timing.fps = 40.0;
    info->timing.sample_rate = 44100.0;
    info->geometry.base_width = static_cast<unsigned>(g_videoWidth);
    info->geometry.base_height = static_cast<unsigned>(g_videoHeight);
    info->geometry.max_width = 3840;
    info->geometry.max_height = 2160;
    info->geometry.aspect_ratio = static_cast<float>(g_videoWidth) / static_cast<float>(g_videoHeight);
}

RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device)
{
    (void)port;
    (void)device;
}

RETRO_API void retro_reset() {}


static void drawSoftwareCursor(std::vector<uint32_t>& fb, int width, int height, int32_t x, int32_t y)
{
    if (x < 0 || y < 0 || x >= width || y >= height)
        return;

    auto plot = [&](int32_t px, int32_t py, uint32_t color) {
        if (px < 0 || py < 0 || px >= width || py >= height)
            return;
        fb[static_cast<size_t>(py) * width + px] = color;
    };

    constexpr uint32_t kWhite = 0xFFFFFFFFu;
    constexpr uint32_t kBlack = 0xFF000000u;

    for (int i = -5; i <= 5; i++)
    {
        plot(x + i, y, kBlack);
        plot(x, y + i, kBlack);
    }
    for (int i = -4; i <= 4; i++)
    {
        plot(x + i, y, kWhite);
        plot(x, y + i, kWhite);
    }
    plot(x, y, kBlack);
}

RETRO_API void retro_run()
{
    static int frameCount = 0;
    static bool sceneInitialized = false;
    static int clearViewportInhibitFrames = 0;
    frameCount++;

    static bool requestedMinAudioLatency = false;
    if (!requestedMinAudioLatency && g_environment)
    {
        unsigned latencyMs = 200;
        g_environment(RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY, &latencyMs);
        requestedMinAudioLatency = true;
    }

    // Only re-check core options when RetroArch indicates they changed.
    if (g_environment)
    {
        bool updated = false;
        if (g_environment(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &updated) && updated)
        {
            checkAudioOptions();
        }
    }

    if (g_inputPoll)
    {
        g_inputPoll();
    }

    // Feed input into OpenRCT2 UI context
    if (g_inputState)
    {
        auto* ui = OpenRCT2::Libretro::GetLibretroUiContext();
        if (ui != nullptr)
        {
            ui->BeginInputFrame();

            applyRequestedResize(ui);

            static bool prevLeft = false;
            static bool prevRight = false;
            static bool prevMiddle = false;
            static std::vector<uint8_t> keys(512, 0);

            static int16_t prevPointerX = 0;
            static int16_t prevPointerY = 0;
            static int32_t pointerActiveFrames = 0;

            static bool prevPadStart = false;
            static float padMouseAccumX = 0.0f;
            static float padMouseAccumY = 0.0f;
            static float padScrollAccumX = 0.0f;
            static float padScrollAccumY = 0.0f;

            static int32_t mouseX = kBaseWidth / 2;
            static int32_t mouseY = kBaseHeight / 2;

            // Prefer absolute pointer input when active (more reliable in RetroArch than relative mouse deltas).
            // Pointer coordinates are in [-0x7fff, 0x7fff].
            int16_t pointerX = static_cast<int16_t>(g_inputState(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X));
            int16_t pointerY = static_cast<int16_t>(g_inputState(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y));
            bool pointerPressed = g_inputState(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED) != 0;

            if (pointerX != prevPointerX || pointerY != prevPointerY || pointerPressed)
            {
                pointerActiveFrames = 60;
                prevPointerX = pointerX;
                prevPointerY = pointerY;
            }
            else if (pointerActiveFrames > 0)
            {
                pointerActiveFrames--;
            }

            if (pointerActiveFrames > 0)
            {
                constexpr int32_t kPointerRange = 0x7fff;
                mouseX = (static_cast<int32_t>(pointerX) + kPointerRange) * (g_videoWidth - 1) / (2 * kPointerRange);
                mouseY = (static_cast<int32_t>(pointerY) + kPointerRange) * (g_videoHeight - 1) / (2 * kPointerRange);
            }
            else
            {
                int32_t dx = g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X);
                int32_t dy = g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_Y);
                mouseX += dx;
                mouseY += dy;
            }

            if (mouseX < 0)
                mouseX = 0;
            if (mouseY < 0)
                mouseY = 0;
            if (mouseX >= g_videoWidth)
                mouseX = g_videoWidth - 1;
            if (mouseY >= g_videoHeight)
                mouseY = g_videoHeight - 1;

            ui->SetMousePosition(mouseX, mouseY);

            const bool padA = g_inputState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A) != 0;
            const bool padB = g_inputState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B) != 0;
            const bool padX = g_inputState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_X) != 0;
            const bool padStart = g_inputState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START) != 0;

            const int16_t lsX = static_cast<int16_t>(g_inputState(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X));
            const int16_t lsY = static_cast<int16_t>(g_inputState(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y));
            const int16_t rsX = static_cast<int16_t>(g_inputState(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X));
            const int16_t rsY = static_cast<int16_t>(g_inputState(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y));

            constexpr int16_t kPadDeadzone = 8000;
            auto stickToPixels = [&](int16_t v, float& accum, float maxPixelsPerFrame) -> int32_t {
                if (std::abs(v) <= kPadDeadzone)
                    return 0;
                float sign = (v < 0) ? -1.0f : 1.0f;
                float normalised = (std::abs(v) - kPadDeadzone) / static_cast<float>(32767 - kPadDeadzone);
                accum += sign * normalised * maxPixelsPerFrame;
                int32_t pixels = static_cast<int32_t>(accum);
                accum -= pixels;
                return pixels;
            };

            const int32_t padDx = stickToPixels(lsX, padMouseAccumX, 12.0f);
            const int32_t padDy = stickToPixels(lsY, padMouseAccumY, 12.0f);
            if (padDx != 0 || padDy != 0)
            {
                mouseX = std::clamp(mouseX + padDx, 0, g_videoWidth - 1);
                mouseY = std::clamp(mouseY + padDy, 0, g_videoHeight - 1);
                ui->SetMousePosition(mouseX, mouseY);
            }

            const int32_t scrollX = stickToPixels(rsX, padScrollAccumX, 16.0f);
            const int32_t scrollY = stickToPixels(rsY, padScrollAccumY, 16.0f);
            OpenRCT2::Ui::GetInputManager().setAnalogueScroll({ scrollX, scrollY });

            // Swap mapping per request: A = right click, B = left click.
            bool left = (g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_LEFT) != 0) || padB;
            bool right = (g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_RIGHT) != 0) || padA;
            bool middle = (g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_MIDDLE) != 0) || padX;

            // Merge pointer press into left click when pointer is being used.
            if (pointerActiveFrames > 0)
            {
                left = left || pointerPressed;
            }

            const ScreenCoordsXY mousePos = { mouseX, mouseY };

            if (left != prevLeft)
            {
                ui->SetMouseButton(0, left);
                OpenRCT2::StoreMouseInput(left ? OpenRCT2::MouseState::leftPress : OpenRCT2::MouseState::leftRelease, mousePos);
                OpenRCT2::Ui::InputEvent ie;
                ie.deviceKind = OpenRCT2::Ui::InputDeviceKind::mouse;
                ie.modifiers = translate_retro_mods(g_lastKeyModifiers);
                ie.button = SDL_BUTTON_LEFT;
                ie.state = left ? OpenRCT2::Ui::InputEventState::down : OpenRCT2::Ui::InputEventState::release;
                OpenRCT2::Ui::GetInputManager().queueInputEvent(std::move(ie));
                prevLeft = left;
            }
            if (right != prevRight)
            {
                ui->SetMouseButton(1, right);
                OpenRCT2::StoreMouseInput(right ? OpenRCT2::MouseState::rightPress : OpenRCT2::MouseState::rightRelease, mousePos);
                OpenRCT2::Ui::InputEvent ie;
                ie.deviceKind = OpenRCT2::Ui::InputDeviceKind::mouse;
                ie.modifiers = translate_retro_mods(g_lastKeyModifiers);
                ie.button = SDL_BUTTON_RIGHT;
                ie.state = right ? OpenRCT2::Ui::InputEventState::down : OpenRCT2::Ui::InputEventState::release;
                OpenRCT2::Ui::GetInputManager().queueInputEvent(std::move(ie));
                prevRight = right;
            }
            if (middle != prevMiddle)
            {
                ui->SetMouseButton(2, middle);
                OpenRCT2::Ui::InputEvent ie;
                ie.deviceKind = OpenRCT2::Ui::InputDeviceKind::mouse;
                ie.modifiers = translate_retro_mods(g_lastKeyModifiers);
                ie.button = SDL_BUTTON_MIDDLE;
                ie.state = middle ? OpenRCT2::Ui::InputEventState::down : OpenRCT2::Ui::InputEventState::release;
                OpenRCT2::Ui::GetInputManager().queueInputEvent(std::move(ie));
                prevMiddle = middle;
            }

            int wheelUp = g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELUP);
            int wheelDown = g_inputState(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELDOWN);
            if (wheelUp)
                ui->AddMouseWheel(1);
            if (wheelDown)
                ui->AddMouseWheel(-1);

            if (padStart && !prevPadStart)
            {
                auto& sm = OpenRCT2::Ui::GetShortcutManager();
                auto* shortcut = sm.getShortcut(OpenRCT2::Ui::ShortcutId::kInterfaceShowOptions);
                if (shortcut != nullptr && shortcut->action)
                {
                    shortcut->action();
                }
            }
            prevPadStart = padStart;

            // Provide modifier state to shortcut system (from last keyboard callback)
            OpenRCT2::Ui::GetInputManager().setModifierState(translate_retro_mods_to_input_manager(g_lastKeyModifiers));

            // Provide mouse hold state bitmask (LMB/RMB/MMB -> bits 0..)
            uint32_t mouseMask = 0;
            if (left)
                mouseMask |= 1u << 0;
            if (right)
                mouseMask |= 1u << 1;
            if (middle)
                mouseMask |= 1u << 2;
            OpenRCT2::Ui::GetInputManager().setMouseState(mouseMask);

            auto uiKeys = ui->GetKeysState();
            if (uiKeys)
            {
                std::memcpy(keys.data(), uiKeys, 512);
            }
            OpenRCT2::Ui::GetInputManager().setKeyboardState(keys);

            g_lastCursorX = mouseX;
            g_lastCursorY = mouseY;
        }
    }

    static std::vector<uint32_t> framebuffer;
    if (framebuffer.size() != static_cast<size_t>(g_videoWidth) * g_videoHeight)
    {
        framebuffer.resize(static_cast<size_t>(g_videoWidth) * g_videoHeight);
    }
    bool hasRenderedContent = false;

    if (g_context)
    {
        try
        {
            if (!sceneInitialized && frameCount >= 5 && g_contentPath.empty())
            {
                sceneInitialized = true;
                try
                {
                    g_context->SetActiveScene(g_context->GetTitleScene());
                    clearViewportInhibitFrames = 120;
                }
                catch (...)
                {
                }
            }

            // Run OpenRCT2 game logic
            g_context->RunFrame();

            // Audio output - send to RetroArch before heavy rendering work.
            if (g_audioSampleBatch || g_audioSample)
            {
                // Generate the correct number of audio frames based on elapsed time between calls.
                // This keeps audio stable when the in-game FPS limiter is changed (e.g. 30/60/unrestricted).
                constexpr uint32_t kAudioSampleRate = 44100;
                static bool hasLastAudioTime = false;
                static std::chrono::steady_clock::time_point lastAudioTime;
                static uint64_t audioRemainder = 0; // Fractional remainder in units of (samples * microseconds)

                const auto now = std::chrono::steady_clock::now();
                uint64_t dtUs = 25000;
                if (hasLastAudioTime)
                {
                    const auto delta = std::chrono::duration_cast<std::chrono::microseconds>(now - lastAudioTime);
                    dtUs = static_cast<uint64_t>(std::max<int64_t>(0, delta.count()));
                }
                lastAudioTime = now;
                hasLastAudioTime = true;

                // Avoid trying to generate huge buffers after stalls/pauses.
                if (dtUs > 250000)
                    dtUs = 250000;

                const uint64_t total = audioRemainder + (dtUs * static_cast<uint64_t>(kAudioSampleRate));
                const size_t audioFramesThisTick = static_cast<size_t>(total / 1000000ULL);
                audioRemainder = total % 1000000ULL;

                static std::vector<int16_t> audioBuffer;
                if (audioBuffer.size() < audioFramesThisTick * 2)
                {
                    audioBuffer.resize(audioFramesThisTick * 2);
                }


                if (g_audioTestTone)
                {
                    static double phase = 0.0;
                    constexpr double freq = 440.0;
                    constexpr double sampleRate = 44100.0;
                    constexpr double twoPi = 6.283185307179586;
                    for (size_t i = 0; i < audioFramesThisTick; i++)
                    {
                        double s = std::sin(phase) * 0.6;
                        int16_t v = static_cast<int16_t>(std::clamp(s * 32767.0, -32768.0, 32767.0));
                        audioBuffer[i * 2 + 0] = v;
                        audioBuffer[i * 2 + 1] = v;
                        phase += twoPi * freq / sampleRate;
                        if (phase >= twoPi)
                            phase -= twoPi;
                    }
                }
                else if (g_audioMixer)
                {
                    g_audioMixer->GetMixedAudio(audioBuffer.data(), audioFramesThisTick);
                }
                else
                {
                    std::memset(audioBuffer.data(), 0, audioFramesThisTick * 2 * sizeof(int16_t));
                }

                if (g_audioSampleBatch)
                {
                    g_audioSampleBatch(audioBuffer.data(), audioFramesThisTick);
                }
                else
                {
                    // Fallback: feed the per-sample callback
                    for (size_t i = 0; i < audioFramesThisTick; i++)
                    {
                        g_audioSample(audioBuffer[i * 2 + 0], audioBuffer[i * 2 + 1]);
                    }
                }

            }

            if (clearViewportInhibitFrames > 0)
            {
                OpenRCT2::WindowSetFlagForAllViewports(OpenRCT2::VIEWPORT_FLAG_RENDERING_INHIBITED, false);
                clearViewportInhibitFrames--;
            }

            // Get the drawing engine's rendered content
            auto* drawingEngine = g_context->GetDrawingEngine();

            if (drawingEngine)
            {
                // Trigger actual drawing - this paints the game content
                drawingEngine->BeginDraw();
                drawingEngine->PaintWindows();
                drawingEngine->PaintWeather();
                drawingEngine->EndDraw();

                // Get the render target with the pixel data
                RenderTarget* rt = drawingEngine->GetDrawingPixelInfo();

                if (rt && rt->bits && rt->width > 0 && rt->height > 0)
                {
                    // Convert 8-bit paletted to 32-bit XRGB using the global palette
                    const auto& palette = ::gPalette;

                    int srcWidth = rt->width;
                    int srcHeight = rt->height;
                    int srcPitch = rt->width + rt->pitch;

                    for (int y = 0; y < g_videoHeight && y < srcHeight; y++)
                    {
                        for (int x = 0; x < g_videoWidth && x < srcWidth; x++)
                        {
                            size_t srcIdx = static_cast<size_t>(y) * srcPitch + x;
                            size_t dstIdx = static_cast<size_t>(y) * g_videoWidth + x;

                            uint8_t paletteIdx = rt->bits[srcIdx];
                            uint8_t r = palette[paletteIdx].Red;
                            uint8_t g = palette[paletteIdx].Green;
                            uint8_t b = palette[paletteIdx].Blue;

                            framebuffer[dstIdx] = 0xFF000000u | (r << 16) | (g << 8) | b;
                        }
                    }
                    hasRenderedContent = true;
                }
            }
        }
        catch (...)
        {
        }
    }

    // If no rendered content, show test pattern
    if (!hasRenderedContent)
    {
        for (int y = 0; y < g_videoHeight; y++)
        {
            for (int x = 0; x < g_videoWidth; x++)
            {
                size_t idx = static_cast<size_t>(y) * g_videoWidth + x;
                uint8_t rv = static_cast<uint8_t>((x * 255) / g_videoWidth);
                uint8_t gv = static_cast<uint8_t>((y * 255) / g_videoHeight);
                uint8_t bv = static_cast<uint8_t>((frameCount * 2) % 256);
                framebuffer[idx] = 0xFF000000u | (rv << 16) | (gv << 8) | bv;
            }
        }
    }

    // Draw software cursor into framebuffer
    drawSoftwareCursor(framebuffer, g_videoWidth, g_videoHeight, g_lastCursorX, g_lastCursorY);

    // Submit frame to RetroArch
    if (g_useHardwareRendering && g_hwContextReady && g_videoRefresh)
    {
        // OpenGL hardware rendering path
        // Bind the frontend's framebuffer
        uintptr_t fbo = g_hwRender.get_current_framebuffer ? g_hwRender.get_current_framebuffer() : 0;
        glBindFramebuffer_ptr(GL_FRAMEBUFFER, static_cast<unsigned int>(fbo));

        glViewport_ptr(0, 0, g_videoWidth, g_videoHeight);
        glClearColor_ptr(0.0f, 0.0f, 0.0f, 1.0f);
        glClear_ptr(GL_COLOR_BUFFER_BIT);

        // Upload framebuffer to texture
        glActiveTexture_ptr(GL_TEXTURE0);
        glBindTexture_ptr(GL_TEXTURE_2D, g_glTexture);

        if (g_glTextureWidth != g_videoWidth || g_glTextureHeight != g_videoHeight)
        {
            // Reallocate texture if size changed
            glTexImage2D_ptr(GL_TEXTURE_2D, 0, GL_RGBA, g_videoWidth, g_videoHeight, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, framebuffer.data());
            g_glTextureWidth = g_videoWidth;
            g_glTextureHeight = g_videoHeight;
        }
        else
        {
            // Just update the texture data
            glTexSubImage2D_ptr(GL_TEXTURE_2D, 0, 0, 0, g_videoWidth, g_videoHeight, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, framebuffer.data());
        }

        // Draw fullscreen quad
        glDisable_ptr(GL_DEPTH_TEST);
        glDisable_ptr(GL_BLEND);

        glUseProgram_ptr(g_glProgram);
        int texLoc = glGetUniformLocation_ptr(g_glProgram, "uTexture");
        glUniform1i_ptr(texLoc, 0);

        glBindVertexArray_ptr(g_glVAO);
        glDrawArrays_ptr(GL_TRIANGLES, 0, 6);
        glBindVertexArray_ptr(0);

        glUseProgram_ptr(0);
        glBindTexture_ptr(GL_TEXTURE_2D, 0);

        // Signal HW frame is ready
        g_videoRefresh(RETRO_HW_FRAME_BUFFER_VALID, g_videoWidth, g_videoHeight, 0);
    }
    else if (g_videoRefresh)
    {
        // Software rendering path
        g_videoRefresh(framebuffer.data(), g_videoWidth, g_videoHeight, g_videoWidth * static_cast<int>(sizeof(uint32_t)));
    }
}

RETRO_API size_t retro_serialize_size() { return 0; }
RETRO_API bool retro_serialize(void* data, size_t size)
{
    (void)data;
    (void)size;
    return false;
}

RETRO_API bool retro_unserialize(const void* data, size_t size)
{
    (void)data;
    (void)size;
    return false;
}

RETRO_API void retro_cheat_reset() {}
RETRO_API void retro_cheat_set(unsigned index, bool enabled, const char* code)
{
    (void)index;
    (void)enabled;
    (void)code;
}

RETRO_API bool retro_load_game(const struct retro_game_info* info)
{
    g_contentPath.clear();
    if (info && info->path)
    {
        g_contentPath = info->path;
    }

    try
    {
        // Switch to non-headless mode with full UI support
        gOpenRCT2Headless = false;

        // IMPORTANT: set custom paths BEFORE creating the platform environment.
        // CreatePlatformEnvironment() reads these globals to build its base paths.
        std::string openrct2DataPath;
        std::string rct2DataPath;
        std::string userDataPath;
        const bool isInstallDescriptor = !g_contentPath.empty() && EndsWithCaseInsensitive(g_contentPath, ".openrct2");

        bool isGameDataZip = false;
        std::string extractedRoot;
        std::string zipContentPath;
        TryGetZipArchivePathFromContentPath(g_contentPath, zipContentPath);
        const bool hasZipContent = !zipContentPath.empty();
        const std::string& zipPathToUse = hasZipContent ? zipContentPath : g_contentPath;

        // If the launched content is a zip (or an archive path like zip#file), treat it as a game-data zip.
        // We do NOT silently fall back to system/openrct2, because that makes failures confusing.
        if (!isInstallDescriptor && !zipPathToUse.empty() && EndsWithCaseInsensitive(zipPathToUse, ".zip"))
        {
            isGameDataZip = true;

            if (!EnsureExtractedZipGameData(zipPathToUse, extractedRoot))
            {
                return false;
            }

            if (!TryDetectExtractedGameDataPaths(extractedRoot, openrct2DataPath, rct2DataPath))
            {
                return false;
            }
        }

        if (isInstallDescriptor)
        {
            if (!ParseOpenRCT2InstallDescriptor(g_contentPath, openrct2DataPath, rct2DataPath, userDataPath))
            {
                return false;
            }

            // Descriptor may omit any/all entries; fall back to RetroArch system/save directories.
        }

        if (openrct2DataPath.empty() && !g_systemDirectory.empty())
        {
            openrct2DataPath = g_systemDirectory + "/openrct2";
        }
        if (rct2DataPath.empty() && !g_systemDirectory.empty())
        {
            rct2DataPath = g_systemDirectory + "/openrct2/RCT";
        }
        if (userDataPath.empty() && !g_saveDirectory.empty())
        {
            userDataPath = g_saveDirectory;
        }

        if (!openrct2DataPath.empty())
            ::gCustomOpenRCT2DataPath = openrct2DataPath;
        if (!rct2DataPath.empty())
            ::gCustomRCT2DataPath = rct2DataPath;
        if (!userDataPath.empty())
            ::gCustomUserDataPath = userDataPath;

        // When launching via a game-data zip / descriptor, force the startup action to Title.
        // Otherwise OpenRCT2 may resume/open the last park depending on saved state/config.
        if (isInstallDescriptor || isGameDataZip)
        {
            gOpenRCT2StartupAction = StartupAction::Title;
            std::memset(gOpenRCT2StartupActionPath, 0, sizeof(gOpenRCT2StartupActionPath));
        }

        auto env = OpenRCT2::CreatePlatformEnvironment();

        auto audioContext = OpenRCT2::Libretro::CreateLibretroAudioContext();
        // Store a pointer to the mixer for audio output in retro_run
        auto* libretroAudioCtx = static_cast<OpenRCT2::Libretro::LibretroAudioContext*>(audioContext.get());
        g_audioMixer = libretroAudioCtx->GetLibretroMixer();

        auto uiContext = OpenRCT2::Libretro::CreateLibretroUiContext();
        g_context = OpenRCT2::CreateContext(std::move(env), std::move(audioContext), std::move(uiContext));

        if (!g_context || !g_context->Initialise())
        {
            g_context.reset();
            return false;
        }

        // Initialize and resize the drawing engine
        g_context->InitialiseDrawingEngine();
        auto* drawingEngine = g_context->GetDrawingEngine();
        if (drawingEngine)
        {
            drawingEngine->Resize(static_cast<uint32_t>(g_videoWidth), static_cast<uint32_t>(g_videoHeight));
        }

        if (!g_contentPath.empty())
        {
            if (!isInstallDescriptor && !isGameDataZip)
            {
                g_context->LoadParkFromFile(g_contentPath);
            }
        }

        return true;
    }
    catch (...)
    {
        g_context.reset();
        return false;
    }
}

RETRO_API bool retro_load_game_special(unsigned game_type, const struct retro_game_info* info, size_t num_info)
{
    (void)game_type;
    (void)info;
    (void)num_info;
    return false;
}

RETRO_API void retro_unload_game()
{
    g_context.reset();
    g_contentPath.clear();
}

RETRO_API unsigned retro_get_region() { return RETRO_REGION_NTSC; }
RETRO_API void* retro_get_memory_data(unsigned id)
{
    (void)id;
    return nullptr;
}

RETRO_API size_t retro_get_memory_size(unsigned id)
{
    (void)id;
    return 0;
}

} // extern "C"

