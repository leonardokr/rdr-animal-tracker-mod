#include "core/rdr_natives.hpp"

#include <windows.h>
#include <atomic>
#include <cctype>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace {

constexpr size_t kThrOffThreadId = 0x08;
constexpr size_t kThrOffState    = 0x14;
constexpr size_t kActorTableCap  = 128;
constexpr size_t kMaxPopZones    = 256;
constexpr size_t kMaxPopSetSlots = 2048;
constexpr size_t kPopZoneVtableNameSlotOffset = 0x1D0;

struct RawPopZone {
    uint32_t volumeHandle = 0;
    uint32_t popSetHandle = 0;
};

/**
 * RAGE scrNativeCallContext layout verified in RDR1 (PC x64).
 */
struct alignas(16) ScrNativeCallContext {
    uint64_t* retPtr = nullptr;
    uint32_t  argCount = 0;
    uint32_t  pad0 = 0;
    uint64_t* argsPtr = nullptr;
    int32_t   dataCount = 0;
    int32_t   pad1 = 0;
    void*     origVecs[4] = {};
    float     bufferVecs[4][4] = {};
};

struct TextSection {
    const uint8_t* start = nullptr;
    size_t size = 0;
};

using ScrThreadUpdateFn = uint32_t (*)(void* self, uint32_t opsToExecute);

ScrThreadUpdateFn g_origScrThreadUpdate = nullptr;
RdrNatives::TickCallback g_tickCb = nullptr;
void* g_tickUserData = nullptr;
std::atomic<bool> g_inTick{ false };
std::atomic<uint64_t> g_lastTickMs{ 0 };

/**
 * Hooked rage::scrThread::Update executing the original thread tick and invoking
 * our registered callback at 5 Hz on the main game script thread.
 */
uint32_t hookedScrThreadUpdate(void* self, uint32_t opsToExecute) {
    uint32_t res = g_origScrThreadUpdate ? g_origScrThreadUpdate(self, opsToExecute) : 0;

    if (g_tickCb) {
        uint64_t now = GetTickCount64();
        uint64_t prev = g_lastTickMs.load(std::memory_order_relaxed);
        if (now - prev >= 200) {
            bool expected = false;
            if (g_inTick.compare_exchange_strong(expected, true, std::memory_order_acquire)) {
                g_lastTickMs.store(now, std::memory_order_relaxed);
                g_tickCb(g_tickUserData);
                g_inTick.store(false, std::memory_order_release);
            }
        }
    }
    return res;
}

TextSection getModuleSection(HMODULE hMod, const char* sectionName) {
    TextSection res;
    if (!hMod || !sectionName) return res;
    auto* base = reinterpret_cast<const uint8_t*>(hMod);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return res;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return res;

    size_t nameLen = std::strlen(sectionName);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s) {
        if (std::strncmp(reinterpret_cast<const char*>(sec[s].Name), sectionName, 8) == 0 &&
            (nameLen >= 8 || sec[s].Name[nameLen] == '\0')) {
            res.start = base + sec[s].VirtualAddress;
            res.size = sec[s].Misc.VirtualSize;
            return res;
        }
    }
    return res;
}

TextSection getTextSection(HMODULE hMod) {
    return getModuleSection(hMod, ".text");
}

uintptr_t resolveRipRel32(const uint8_t* dispPtr) {
    int32_t disp = 0;
    std::memcpy(&disp, dispPtr, sizeof(disp));
    uintptr_t nextRip = reinterpret_cast<uintptr_t>(dispPtr + 4);
    return static_cast<uintptr_t>(static_cast<intptr_t>(nextRip) + disp);
}

uint32_t joaatLower(const char* str) {
    uint32_t h = 0;
    for (size_t i = 0; str[i] != '\0'; ++i) {
        unsigned char c = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(str[i])));
        h += c;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

uintptr_t findSmThreads(const TextSection& text) {
    if (!text.start || text.size < 32) return 0;
    for (size_t i = 0; i + 17 <= text.size; ++i) {
        const uint8_t* p = text.start + i;
        if (p[0] == 0x8B && p[1] == 0xD6 &&
            p[2] == 0x48 && p[3] == 0x8B && p[4] == 0x05 &&
            p[9] == 0x48 && p[10] == 0x8B && p[11] == 0x0C && p[12] == 0x03 &&
            p[13] == 0x4C && p[14] == 0x89 && p[15] == 0x79 && p[16] == 0x38) {
            return resolveRipRel32(p + 5);
        }
    }
    return 0;
}

void findActorTable(const TextSection& text, uintptr_t& outGohTable, uintptr_t& outActorTable) {
    if (!text.start || text.size < 80) return;
    for (size_t i = 0; i + 64 <= text.size; ++i) {
        const uint8_t* p = text.start + i;
        if (p[0] == 0x48 && p[1] == 0x8B && p[2] == 0x05 &&
            p[7] == 0x0F && p[8] == 0xB7 && p[9] == 0xD1 &&
            p[10] == 0x48 && p[11] == 0x03 && p[12] == 0xD2 &&
            p[13] == 0xC1 && p[14] == 0xE9 && p[15] == 0x10 &&
            p[16] == 0x66 && p[17] == 0x39 && p[18] == 0x4C && p[19] == 0xD0 && p[20] == 0x08 &&
            p[27] == 0x48 && p[28] == 0x8B && p[29] == 0x04 && p[30] == 0xD0 &&
            p[31] == 0x0F && p[32] == 0xB6 && p[33] == 0x48 && p[34] == 0x2C &&
            p[35] == 0x80 && p[36] == 0xF9 && p[37] == 0x0F &&
            p[49] == 0x8B && p[50] == 0x88 && p[51] == 0xB0 && p[52] == 0x00 &&
            p[55] == 0x4C && p[56] == 0x8B && p[57] == 0x05) {
            outGohTable = resolveRipRel32(p + 3);
            outActorTable = resolveRipRel32(p + 58);
            return;
        }
    }
}

uintptr_t findPopSetTable(const TextSection& text) {
    if (!text.start || text.size < 32) return 0;
    for (size_t i = 0; i + 26 <= text.size; ++i) {
        const uint8_t* p = text.start + i;
        if (p[0] == 0x48 && p[1] == 0x8B && p[2] == 0x05 &&
            p[7] == 0x8B && p[8] == 0xDA &&
            p[9] == 0x44 && p[10] == 0x8B && p[11] == 0x41 && p[12] == 0x70 &&
            p[13] == 0x4C && p[14] == 0x8B && p[15] == 0x0D &&
            p[20] == 0x41 && p[21] == 0x0F && p[22] == 0xB7 && p[23] == 0xC8) {
            return resolveRipRel32(p + 16);
        }
    }
    return 0;
}

uintptr_t findGohPopZoneVtable(const TextSection& text, const TextSection& rdata) {
    if (!text.start || !rdata.start || rdata.size < 16) return 0;
    static const char kClassName[] = "gohPopZone";
    constexpr size_t kNameLen = sizeof(kClassName);

    uintptr_t strAddr = 0;
    for (size_t i = 0; i + kNameLen <= rdata.size; ++i) {
        if (std::memcmp(rdata.start + i, kClassName, kNameLen) == 0) {
            strAddr = reinterpret_cast<uintptr_t>(rdata.start + i);
            break;
        }
    }
    if (!strAddr) return 0;

    uintptr_t fnAddr = 0;
    for (size_t i = 0; i + 8 <= text.size; ++i) {
        const uint8_t* p = text.start + i;
        if (p[0] == 0x48 && p[1] == 0x8D && p[2] == 0x05 && p[7] == 0xC3) {
            if (resolveRipRel32(p + 3) == strAddr) {
                fnAddr = reinterpret_cast<uintptr_t>(p);
                break;
            }
        }
    }
    if (!fnAddr) return 0;

    for (size_t i = kPopZoneVtableNameSlotOffset; i + 8 <= rdata.size; i += 8) {
        uintptr_t val = 0;
        std::memcpy(&val, rdata.start + i, sizeof(val));
        if (val == fnAddr) {
            return reinterpret_cast<uintptr_t>(rdata.start + i - kPopZoneVtableNameSlotOffset);
        }
    }
    return 0;
}

void findActorEnumTable(const TextSection& text, uintptr_t& outTable, uintptr_t& outCount) {
    if (!text.start || text.size < 40) return;
    for (size_t i = 0; i + 35 <= text.size; ++i) {
        const uint8_t* p = text.start + i;
        if (p[0] == 0x0F && p[1] == 0xB7 && p[2] == 0x15 &&
            p[7] == 0x3B && p[8] == 0xC2 && p[9] == 0x7D && p[10] == 0x24 &&
            p[11] == 0x8B && p[12] == 0xD0 &&
            p[13] == 0x48 && p[14] == 0x8B && p[15] == 0x05 &&
            p[20] == 0x48 && p[21] == 0x8B && p[22] == 0x0C && p[23] == 0xD0 &&
            p[24] == 0x48 && p[25] == 0x85 && p[26] == 0xC9 &&
            p[29] == 0x48 && p[30] == 0x8B && p[31] == 0x01 &&
            p[32] == 0xFF && p[33] == 0x50 && p[34] == 0x78) {
            outCount = resolveRipRel32(p + 3);
            outTable = resolveRipRel32(p + 16);
            return;
        }
    }
}

/**
 * Scans .text for RDR1's native registration pattern:
 *   4C 8D 05 <disp32>   lea r8, [rip + handler]
 *   BA <hash32>         mov edx, hash
 *   E8 <disp32>         call scrThread::RegisterCommand
 */
uintptr_t findNativeHandlerByHash(const TextSection& text, uint32_t hash) {
    if (!text.start || text.size < 18) return 0;
    uint8_t b0 = static_cast<uint8_t>(hash & 0xFFu);
    uint8_t b1 = static_cast<uint8_t>((hash >> 8) & 0xFFu);
    uint8_t b2 = static_cast<uint8_t>((hash >> 16) & 0xFFu);
    uint8_t b3 = static_cast<uint8_t>((hash >> 24) & 0xFFu);

    for (size_t i = 0; i + 17 <= text.size; ++i) {
        const uint8_t* p = text.start + i;
        if (p[0] == 0x4C && p[1] == 0x8D && p[2] == 0x05 &&
            p[7] == 0xBA && p[8] == b0 && p[9] == b1 && p[10] == b2 && p[11] == b3 &&
            p[12] == 0xE8) {
            return resolveRipRel32(p + 3);
        }
    }
    return 0;
}

inline uint64_t packFloat(float f) {
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return static_cast<uint64_t>(bits);
}

bool safeInvokeNative(
    void (*fn)(void*),
    uint64_t* args,
    uint32_t argCount,
    uint64_t* retBuf,
    ScrNativeCallContext* outCtx)
{
    if (!fn) return false;
    __try {
        ScrNativeCallContext ctx{};
        ctx.retPtr = retBuf;
        ctx.argCount = argCount;
        ctx.argsPtr = args;
        ctx.dataCount = 0;
        fn(&ctx);
        if (outCtx) {
            *outCtx = ctx;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeReadEnumTableHeader(
    uintptr_t enumTableAddr,
    uintptr_t enumCountAddr,
    uintptr_t& outTablePtr,
    uint16_t& outCount)
{
    outTablePtr = 0;
    outCount = 0;
    __try {
        if (!enumTableAddr || !enumCountAddr) return false;
        outTablePtr = *reinterpret_cast<const uintptr_t*>(enumTableAddr);
        outCount = *reinterpret_cast<const uint16_t*>(enumCountAddr);
        return (outTablePtr >= 0x10000 && outCount > 0 && outCount <= 4096);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeBuildEnumCache(
    uintptr_t enumTableAddr,
    uintptr_t enumCountAddr,
    AnimalSpecies* outBuf,
    size_t maxBuf,
    uintptr_t& outTablePtr,
    size_t& outCount,
    size_t& outAnimalCount)
{
    outTablePtr = 0;
    outCount = 0;
    outAnimalCount = 0;
    __try {
        if (!enumTableAddr || !enumCountAddr) return false;
        uintptr_t tbl = *reinterpret_cast<const uintptr_t*>(enumTableAddr);
        uint16_t cnt = *reinterpret_cast<const uint16_t*>(enumCountAddr);
        if (tbl < 0x10000 || cnt == 0 || cnt > maxBuf) return false;

        size_t animalCnt = 0;
        for (uint16_t i = 0; i < cnt; ++i) {
            outBuf[i] = AnimalSpecies::Unknown;
            uintptr_t enumObj = *reinterpret_cast<const uintptr_t*>(tbl + static_cast<size_t>(i) * 8);
            if (enumObj < 0x10000) continue;
            uintptr_t nameHolder = *reinterpret_cast<const uintptr_t*>(enumObj + 0x18);
            if (nameHolder < 0x10000) continue;
            const char* key = *reinterpret_cast<const char* const*>(nameHolder + 0x10);
            if (reinterpret_cast<uintptr_t>(key) < 0x10000 || key[0] == '\0') continue;
            AnimalSpecies sp = AnimalCatalog::classifyEnumKey(key);
            outBuf[i] = sp;
            if (sp != AnimalSpecies::Unknown) {
                animalCnt++;
            }
        }
        outTablePtr = tbl;
        outCount = cnt;
        outAnimalCount = animalCnt;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

size_t safeEnumerateLiveAnimals(
    uintptr_t actorTableAddr,
    const AnimalSpecies* enumMap,
    size_t enumCount,
    RawAnimalActor* outArr,
    size_t maxOut)
{
    size_t found = 0;
    __try {
        if (!actorTableAddr || !enumMap || enumCount == 0) return 0;
        uintptr_t tbl = *reinterpret_cast<const uintptr_t*>(actorTableAddr);
        if (tbl < 0x10000) return 0;
        uintptr_t sentinel = *reinterpret_cast<const uintptr_t*>(tbl);

        for (size_t i = 1; i < kActorTableCap && found < maxOut; ++i) {
            uintptr_t actorPtr = *reinterpret_cast<const uintptr_t*>(tbl + i * 16);
            if (actorPtr < 0x10000 || actorPtr == sentinel) continue;

            int32_t aenum = *reinterpret_cast<const int32_t*>(actorPtr + 0x108);
            if (aenum < 0 || static_cast<size_t>(aenum) >= enumCount) continue;

            AnimalSpecies sp = enumMap[aenum];
            if (sp == AnimalSpecies::Unknown) continue;

            uint32_t handle = *reinterpret_cast<const uint32_t*>(actorPtr + 0x188);
            if (handle == 0) continue;

            outArr[found].handle = handle;
            outArr[found].actorEnum = aenum;
            outArr[found].species = sp;
            found++;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return found;
    }
    return found;
}

size_t safeEnumeratePopZones(
    uintptr_t gohTableAddr,
    uintptr_t gohPopZoneVtable,
    RawPopZone* outArr,
    size_t maxOut)
{
    size_t found = 0;
    __try {
        if (!gohTableAddr || !gohPopZoneVtable || !outArr || maxOut == 0) return 0;
        uintptr_t tbl = *reinterpret_cast<const uintptr_t*>(gohTableAddr);
        if (tbl < 0x10000) return 0;

        uint32_t cap = *reinterpret_cast<const uint32_t*>(tbl - 0x30);
        if (cap == 0 || cap > 16384) {
            cap = 6032;
        }

        for (uint32_t i = 0; i < cap && found < maxOut; ++i) {
            uintptr_t obj = *reinterpret_cast<const uintptr_t*>(tbl + static_cast<size_t>(i) * 16);
            if (obj < 0x10000) continue;
            if (*reinterpret_cast<const uintptr_t*>(obj) != gohPopZoneVtable) continue;
            if (*reinterpret_cast<const uint8_t*>(obj + 0x2C) != 0x13) continue;

            uint32_t volH = *reinterpret_cast<const uint32_t*>(obj + 0x70);
            uint32_t psH = *reinterpret_cast<const uint32_t*>(obj + 0xEC);
            if (volH == 0 || psH == 0) continue;

            outArr[found].volumeHandle = volH;
            outArr[found].popSetHandle = psH;
            found++;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return found;
    }
    return found;
}

void safeCollectPopSetSpecies(
    uintptr_t popSetTableAddr,
    uint32_t popSetHandle,
    const AnimalSpecies* enumMap,
    size_t enumCount,
    bool* outSpawnable,
    size_t speciesCount)
{
    __try {
        if (!popSetTableAddr || !enumMap || enumCount == 0 || !outSpawnable) return;
        uintptr_t tbl = *reinterpret_cast<const uintptr_t*>(popSetTableAddr);
        if (tbl < 0x10000) return;

        uint32_t slot = popSetHandle & 0xFFFFu;
        uint16_t gen = static_cast<uint16_t>((popSetHandle >> 16) & 0xFFFFu);
        if (slot >= kMaxPopSetSlots) return;

        uintptr_t entryAddr = tbl + static_cast<size_t>(slot) * 16;
        uintptr_t psObj = *reinterpret_cast<const uintptr_t*>(entryAddr);
        uint16_t entryGen = *reinterpret_cast<const uint16_t*>(entryAddr + 8);
        if (psObj < 0x10000 || entryGen != gen) return;

        uintptr_t arrPtr = *reinterpret_cast<const uintptr_t*>(psObj);
        uint16_t cnt = *reinterpret_cast<const uint16_t*>(psObj + 8);
        if (arrPtr < 0x10000 || cnt == 0 || cnt > 128) return;

        for (uint16_t m = 0; m < cnt; ++m) {
            int32_t aenum = *reinterpret_cast<const int32_t*>(arrPtr + static_cast<size_t>(m) * 20 + 0x0C);
            if (aenum < 0 || static_cast<size_t>(aenum) >= enumCount) continue;
            AnimalSpecies sp = enumMap[aenum];
            int spIdx = static_cast<int>(sp);
            if (spIdx >= 0 && static_cast<size_t>(spIdx) < speciesCount) {
                outSpawnable[spIdx] = true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

uintptr_t* safeFindScrThreadUpdateSlot(uintptr_t smThreadsAddr) {
    __try {
        if (!smThreadsAddr) return nullptr;
        uintptr_t arrPtr = *reinterpret_cast<const uintptr_t*>(smThreadsAddr);
        uint16_t arrCnt = *reinterpret_cast<const uint16_t*>(smThreadsAddr + 8);
        if (arrPtr < 0x10000 || arrCnt == 0 || arrCnt > 1024) return nullptr;

        const uintptr_t* threads = reinterpret_cast<const uintptr_t*>(arrPtr);
        for (uint16_t i = 0; i < arrCnt; ++i) {
            uintptr_t thr = threads[i];
            if (thr < 0x10000) continue;
            uint32_t tid = *reinterpret_cast<const uint32_t*>(thr + kThrOffThreadId);
            uint32_t state = *reinterpret_cast<const uint32_t*>(thr + kThrOffState);
            if (tid == 0 || state == 2) continue;

            uintptr_t* vtable = *reinterpret_cast<uintptr_t* const*>(thr);
            if (reinterpret_cast<uintptr_t>(vtable) < 0x10000) continue;
            if (vtable[3] >= 0x10000) {
                return &vtable[3];
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    return nullptr;
}

}

bool RdrNatives::init() {
    HMODULE hMain = GetModuleHandleW(nullptr);
    TextSection text = getTextSection(hMain);
    TextSection rdata = getModuleSection(hMain, ".rdata");
    if (!text.start || text.size == 0) return false;

    m_smThreadsAddr = findSmThreads(text);
    findActorTable(text, m_gohTableAddr, m_actorTableAddr);
    findActorEnumTable(text, m_actorEnumTableAddr, m_actorEnumCountAddr);
    m_popSetTableAddr = findPopSetTable(text);
    m_gohPopZoneVtable = findGohPopZoneVtable(text, rdata);

    auto resolve = [&](const char* name) -> NativeHandler {
        return reinterpret_cast<NativeHandler>(findNativeHandlerByHash(text, joaatLower(name)));
    };

    m_fnAddBlipForActor = resolve("ADD_BLIP_FOR_ACTOR");
    m_fnRemoveBlip = resolve("REMOVE_BLIP");
    m_fnIsBlipValid = resolve("IS_BLIP_VALID");
    m_fnSetBlipScale = resolve("SET_BLIP_SCALE");
    m_fnSetBlipColor = resolve("SET_BLIP_COLOR");
    m_fnChangeBlipIcon = resolve("CHANGE_BLIP_ICON");
    m_fnGetBlipOnActor = resolve("GET_BLIP_ON_ACTOR");
    m_fnGetPlayerActor = resolve("GET_PLAYER_ACTOR");
    m_fnGetPosition = resolve("GET_POSITION");
    m_fnIsActorAlive = resolve("IS_ACTOR_ALIVE");
    m_fnIsActorValid = resolve("IS_ACTOR_VALID");
    m_fnIsActorInVolume = resolve("IS_ACTOR_IN_VOLUME");
    m_fnGetMount = resolve("GET_MOUNT");
    m_fnGetRider = resolve("GET_RIDER");
    m_fnIsGamePaused = resolve("IS_GAME_PAUSED");

    if (!m_smThreadsAddr || !m_actorTableAddr || !m_actorEnumTableAddr || !m_actorEnumCountAddr ||
        !m_fnAddBlipForActor || !m_fnRemoveBlip || !m_fnGetPlayerActor || !m_fnGetPosition || !m_fnIsActorValid) {
        return false;
    }

    m_initialized = true;
    return true;
}

bool RdrNatives::refreshEnumCacheIfNeeded() {
    if (!m_initialized) return false;

    uintptr_t liveTbl = 0;
    uint16_t liveCnt = 0;
    if (!safeReadEnumTableHeader(m_actorEnumTableAddr, m_actorEnumCountAddr, liveTbl, liveCnt)) {
        return false;
    }

    if (liveTbl == m_cachedEnumTablePtr &&
        static_cast<size_t>(liveCnt) == m_enumToSpecies.size() &&
        m_cachedAnimalEnumCount > 0) {
        return false;
    }

    std::vector<AnimalSpecies> tmp(4096, AnimalSpecies::Unknown);
    uintptr_t builtTbl = 0;
    size_t cnt = 0;
    size_t animalCnt = 0;
    if (!safeBuildEnumCache(
            m_actorEnumTableAddr,
            m_actorEnumCountAddr,
            tmp.data(),
            tmp.size(),
            builtTbl,
            cnt,
            animalCnt) || cnt == 0) {
        return false;
    }

    tmp.resize(cnt);
    m_enumToSpecies = std::move(tmp);
    m_cachedEnumTablePtr = builtTbl;
    m_cachedAnimalEnumCount = animalCnt;
    return true;
}

bool RdrNatives::installTickHook(TickCallback cb, void* userData) {
    if (m_hooked) return true;
    if (!m_initialized) return false;

    refreshEnumCacheIfNeeded();

    uintptr_t* slot = safeFindScrThreadUpdateSlot(m_smThreadsAddr);
    if (!slot) return false;

    DWORD oldProt = 0;
    if (!VirtualProtect(slot, sizeof(uintptr_t), PAGE_READWRITE, &oldProt)) {
        return false;
    }

    m_hookedVtableSlot = slot;
    m_origUpdatePtr = *slot;
    g_origScrThreadUpdate = reinterpret_cast<ScrThreadUpdateFn>(m_origUpdatePtr);
    g_tickCb = cb;
    g_tickUserData = userData;

    *slot = reinterpret_cast<uintptr_t>(&hookedScrThreadUpdate);
    VirtualProtect(slot, sizeof(uintptr_t), oldProt, &oldProt);

    m_hooked = true;
    return true;
}

void RdrNatives::uninstallTickHook() {
    if (!m_hooked || !m_hookedVtableSlot) return;

    g_tickCb = nullptr;
    g_tickUserData = nullptr;

    DWORD oldProt = 0;
    if (VirtualProtect(m_hookedVtableSlot, sizeof(uintptr_t), PAGE_READWRITE, &oldProt)) {
        *m_hookedVtableSlot = m_origUpdatePtr;
        VirtualProtect(m_hookedVtableSlot, sizeof(uintptr_t), oldProt, &oldProt);
    }

    m_hooked = false;
    m_hookedVtableSlot = nullptr;
}

void RdrNatives::enumerateLiveAnimals(std::vector<RawAnimalActor>& out) const {
    out.clear();
    if (!m_initialized || m_enumToSpecies.empty()) return;

    RawAnimalActor buf[kActorTableCap];
    size_t n = safeEnumerateLiveAnimals(m_actorTableAddr, m_enumToSpecies.data(), m_enumToSpecies.size(), buf, kActorTableCap);
    out.assign(buf, buf + n);
}

bool RdrNatives::isActorInVolume(uint32_t actor, uint32_t volumeHandle) const {
    if (actor == 0 || volumeHandle == 0 || !m_fnIsActorInVolume) return false;
    uint64_t args[2] = { actor, volumeHandle };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnIsActorInVolume, args, 2, ret, nullptr)) return false;
    return static_cast<uint32_t>(ret[0]) != 0;
}

int RdrNatives::collectAreaSpawnableSpecies(
    uint32_t playerActor,
    std::array<bool, AnimalCatalog::kSpeciesCount>& outSpawnable) const
{
    outSpawnable.fill(false);
    if (!m_initialized || playerActor == 0 || m_enumToSpecies.empty() ||
        !m_gohTableAddr || !m_popSetTableAddr || !m_gohPopZoneVtable || !m_fnIsActorInVolume) {
        return 0;
    }

    RawPopZone zones[kMaxPopZones];
    size_t zoneCount = safeEnumeratePopZones(m_gohTableAddr, m_gohPopZoneVtable, zones, kMaxPopZones);
    if (zoneCount == 0) return 0;

    std::unordered_map<uint32_t, bool> volInside;
    volInside.reserve(16);
    std::unordered_set<uint32_t> activePopSets;
    activePopSets.reserve(32);

    int matchedVolumes = 0;
    for (size_t i = 0; i < zoneCount; ++i) {
        uint32_t vh = zones[i].volumeHandle;
        auto it = volInside.find(vh);
        bool inside = false;
        if (it != volInside.end()) {
            inside = it->second;
        } else {
            inside = isActorInVolume(playerActor, vh);
            volInside.emplace(vh, inside);
            if (inside) {
                matchedVolumes++;
            }
        }
        if (inside) {
            activePopSets.insert(zones[i].popSetHandle);
        }
    }

    for (uint32_t psHandle : activePopSets) {
        safeCollectPopSetSpecies(
            m_popSetTableAddr,
            psHandle,
            m_enumToSpecies.data(),
            m_enumToSpecies.size(),
            outSpawnable.data(),
            AnimalCatalog::kSpeciesCount);
    }

    return matchedVolumes;
}

uint32_t RdrNatives::getPlayerActor(int32_t slot) const {
    uint64_t args[1] = { static_cast<uint64_t>(static_cast<uint32_t>(slot)) };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnGetPlayerActor, args, 1, ret, nullptr)) return 0;
    return static_cast<uint32_t>(ret[0]);
}

bool RdrNatives::isActorValid(uint32_t actor) const {
    if (actor == 0) return false;
    uint64_t args[1] = { actor };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnIsActorValid, args, 1, ret, nullptr)) return false;
    return static_cast<uint32_t>(ret[0]) != 0;
}

bool RdrNatives::isActorAlive(uint32_t actor) const {
    if (actor == 0 || !m_fnIsActorAlive) return false;
    uint64_t args[1] = { actor };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnIsActorAlive, args, 1, ret, nullptr)) return false;
    return static_cast<uint32_t>(ret[0]) != 0;
}

bool RdrNatives::getPosition(uint32_t actor, Vec3& outPos) const {
    if (actor == 0 || !m_fnGetPosition) return false;
    float dummy[4] = {};
    uint64_t args[2] = { actor, reinterpret_cast<uintptr_t>(dummy) };
    uint64_t ret[3] = {};
    ScrNativeCallContext ctx{};
    if (!safeInvokeNative(m_fnGetPosition, args, 2, ret, &ctx)) return false;
    if (ctx.dataCount > 0) {
        outPos.x = ctx.bufferVecs[0][0];
        outPos.y = ctx.bufferVecs[0][1];
        outPos.z = ctx.bufferVecs[0][2];
        return (outPos.x > -9999.0f && outPos.x < 9999.0f && outPos.z > -9999.0f && outPos.z < 9999.0f);
    }
    return false;
}

uint32_t RdrNatives::getMount(uint32_t actor) const {
    if (actor == 0 || !m_fnGetMount) return 0;
    uint64_t args[1] = { actor };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnGetMount, args, 1, ret, nullptr)) return 0;
    return static_cast<uint32_t>(ret[0]);
}

uint32_t RdrNatives::getRider(uint32_t actor) const {
    if (actor == 0 || !m_fnGetRider) return 0;
    uint64_t args[1] = { actor };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnGetRider, args, 1, ret, nullptr)) return 0;
    return static_cast<uint32_t>(ret[0]);
}

bool RdrNatives::isGamePaused() const {
    if (!m_fnIsGamePaused) return false;
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnIsGamePaused, nullptr, 0, ret, nullptr)) return false;
    return static_cast<uint32_t>(ret[0]) != 0;
}

uint32_t RdrNatives::getBlipOnActor(uint32_t actor) const {
    if (actor == 0 || !m_fnGetBlipOnActor) return 0;
    uint64_t args[1] = { actor };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnGetBlipOnActor, args, 1, ret, nullptr)) return 0;
    return static_cast<uint32_t>(ret[0]);
}

uint32_t RdrNatives::addBlipForActor(uint32_t actor, int32_t iconId, float fParam2, int32_t iParam3, int32_t iParam4) const {
    if (actor == 0 || !m_fnAddBlipForActor) return 0;
    uint64_t args[5] = {
        actor,
        static_cast<uint64_t>(static_cast<uint32_t>(iconId)),
        packFloat(fParam2),
        static_cast<uint64_t>(static_cast<uint32_t>(iParam3)),
        static_cast<uint64_t>(static_cast<uint32_t>(iParam4))
    };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnAddBlipForActor, args, 5, ret, nullptr)) return 0;
    return static_cast<uint32_t>(ret[0]);
}

void RdrNatives::removeBlip(uint32_t blip) const {
    if (blip == 0 || !m_fnRemoveBlip) return;
    uint64_t args[1] = { blip };
    uint64_t ret[3] = {};
    safeInvokeNative(m_fnRemoveBlip, args, 1, ret, nullptr);
}

bool RdrNatives::isBlipValid(uint32_t blip) const {
    if (blip == 0 || !m_fnIsBlipValid) return false;
    uint64_t args[1] = { blip };
    uint64_t ret[3] = {};
    if (!safeInvokeNative(m_fnIsBlipValid, args, 1, ret, nullptr)) return false;
    return static_cast<uint32_t>(ret[0]) != 0;
}

void RdrNatives::setBlipScale(uint32_t blip, float scale) const {
    if (blip == 0 || !m_fnSetBlipScale) return;
    uint64_t args[2] = { blip, packFloat(scale) };
    uint64_t ret[3] = {};
    safeInvokeNative(m_fnSetBlipScale, args, 2, ret, nullptr);
}

void RdrNatives::setBlipColor(uint32_t blip, float r, float g, float b, float a) const {
    if (blip == 0 || !m_fnSetBlipColor) return;
    uint64_t args[5] = { blip, packFloat(r), packFloat(g), packFloat(b), packFloat(a) };
    uint64_t ret[3] = {};
    safeInvokeNative(m_fnSetBlipColor, args, 5, ret, nullptr);
}

void RdrNatives::changeBlipIcon(uint32_t blip, int32_t iconId) const {
    if (blip == 0 || !m_fnChangeBlipIcon) return;
    uint64_t args[2] = { blip, static_cast<uint64_t>(static_cast<uint32_t>(iconId)) };
    uint64_t ret[3] = {};
    safeInvokeNative(m_fnChangeBlipIcon, args, 2, ret, nullptr);
}
