#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "tracker/animal_catalog.hpp"

/**
 * 3D world-space coordinate in RDR1 (+X East, +Y Up, -Z North).
 */
struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

/**
 * Raw spawned animal actor discovered in g_ActorTable[1..127].
 */
struct RawAnimalActor {
    uint32_t handle = 0;
    int32_t actorEnum = -1;
    AnimalSpecies species = AnimalSpecies::Unknown;
};

/**
 * Low-level RDR1 (PC x64) engine bridge resolving native script handlers via .text AOBs,
 * enumerating live animal actors from g_ActorTable, and invoking natives safely on the
 * main game script thread via a reversible scrThread::Update vtable hook.
 */
class RdrNatives {
public:
    using TickCallback = void (*)(void* userData);

    /**
     * Scans RDR.exe .text for sm_Threads, actor/enum tables, and all required native handlers,
     * and caches the actorEnum -> AnimalSpecies lookup table.
     */
    bool init();

    /**
     * Installs the scrThread::Update vtable hook so cb(userData) runs safely on the game's
     * main script thread. Returns true once hooked (may be retried until a thread spawns).
     */
    bool installTickHook(TickCallback cb, void* userData);

    /**
     * Restores the original scrThread::Update vtable pointer if hooked.
     */
    void uninstallTickHook();

    bool isInitialized() const { return m_initialized; }
    bool isHooked() const { return m_hooked; }

    /**
     * Rebuilds the actorEnum -> AnimalSpecies cache whenever RDR1 loads or resizes its
     * runtime actor enum table (e.g. transitioning from title screen into gameplay or DLC).
     * Returns true if the cache was rebuilt.
     */
    bool refreshEnumCacheIfNeeded();

    /**
     * Enumerates all live animal actors currently in g_ActorTable[1..127] under SEH protection.
     */
    void enumerateLiveAnimals(std::vector<RawAnimalActor>& out) const;

    /**
     * Queries live gohPopZone volumes containing playerActor and marks every animal species
     * present in their active PopSets. Returns the number of matching volumes.
     */
    int collectAreaSpawnableSpecies(
        uint32_t playerActor,
        std::array<bool, AnimalCatalog::kSpeciesCount>& outSpawnable) const;

    bool isActorInVolume(uint32_t actor, uint32_t volumeHandle) const;

    uint32_t getPlayerActor(int32_t slot = 0) const;
    bool isActorValid(uint32_t actor) const;
    bool isActorAlive(uint32_t actor) const;
    bool getPosition(uint32_t actor, Vec3& outPos) const;
    uint32_t getMount(uint32_t actor) const;
    uint32_t getRider(uint32_t actor) const;
    bool isGamePaused() const;

    uint32_t getBlipOnActor(uint32_t actor) const;
    uint32_t addBlipForActor(uint32_t actor, int32_t iconId, float fParam2, int32_t iParam3, int32_t iParam4) const;
    void removeBlip(uint32_t blip) const;
    bool isBlipValid(uint32_t blip) const;
    void setBlipScale(uint32_t blip, float scale) const;
    void setBlipColor(uint32_t blip, float r, float g, float b, float a) const;
    void changeBlipIcon(uint32_t blip, int32_t iconId) const;

private:
    using NativeHandler = void (*)(void* ctx);

    bool m_initialized = false;
    bool m_hooked = false;

    uintptr_t m_smThreadsAddr = 0;
    uintptr_t m_gohTableAddr = 0;
    uintptr_t m_actorTableAddr = 0;
    uintptr_t m_actorEnumTableAddr = 0;
    uintptr_t m_actorEnumCountAddr = 0;
    uintptr_t m_popSetTableAddr = 0;
    uintptr_t m_gohPopZoneVtable = 0;

    uintptr_t m_cachedEnumTablePtr = 0;
    size_t m_cachedAnimalEnumCount = 0;
    std::vector<AnimalSpecies> m_enumToSpecies;

    NativeHandler m_fnAddBlipForActor = nullptr;
    NativeHandler m_fnRemoveBlip = nullptr;
    NativeHandler m_fnIsBlipValid = nullptr;
    NativeHandler m_fnSetBlipScale = nullptr;
    NativeHandler m_fnSetBlipColor = nullptr;
    NativeHandler m_fnChangeBlipIcon = nullptr;
    NativeHandler m_fnGetBlipOnActor = nullptr;
    NativeHandler m_fnGetPlayerActor = nullptr;
    NativeHandler m_fnGetPosition = nullptr;
    NativeHandler m_fnIsActorAlive = nullptr;
    NativeHandler m_fnIsActorValid = nullptr;
    NativeHandler m_fnIsActorInVolume = nullptr;
    NativeHandler m_fnGetMount = nullptr;
    NativeHandler m_fnGetRider = nullptr;
    NativeHandler m_fnIsGamePaused = nullptr;

    uintptr_t* m_hookedVtableSlot = nullptr;
    uintptr_t m_origUpdatePtr = 0;
};
