#pragma once

#include "Config.h"
#include "CoolerPatcher.h"
#include "FilterProbe.h"
#include "Il2CppApi.h"
#include "Log.h"
#include "Paths.h"
#include "SocketResolver.h"

namespace SocketLoader {

    class Addon {
    public:
        static Addon& Get();

        static const char* Name();
        static const char* Version();

        bool Initialize();
        void Tick();
        void Shutdown();

    private:
        Addon() = default;
        Addon(const Addon&) = delete;
        Addon& operator=(const Addon&) = delete;

        bool SetupSockets();

        Paths              m_paths;
        Logger             m_log;
        Config             m_config;
        Il2CppApi          m_api;
        SocketTargets      m_targets;
        CoolerPatcher      m_coolerPatcher;
        FilterProbe        m_filterProbe;
        unsigned long long m_tickCount = 0;
        bool               m_initialized = false;
        bool               m_coolerPending = false;
        bool               m_settled = false;
    };

}