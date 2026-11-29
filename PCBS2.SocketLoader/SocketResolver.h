#pragma once

#include "Il2CppApi.h"

namespace SocketLoader {

    class Logger;

    // Game classes and fields the addon works with, resolved once in XPL_Initialize.
    struct SocketTargets {
        void* image = nullptr;

        // CpuSocketExt: socket names and "in use" flags, indexed by socket id
        void* cpuSocketExtClass = nullptr;
        void* namesField = nullptr;
        void* usedField = nullptr;

        // Parts with a single socket
        void* cpuClass = nullptr;
        void* mbClass = nullptr;
        int   cpuSocketOffset = -1;
        int   mbSocketOffset = -1;

        // Coolers and CPU blocks: SocketRequirement.m_socket is a List<CpuSocket>
        void* partsDbInstanceField = nullptr;
        void* getPartsMethod = nullptr;
        void* coolerClass = nullptr;
        void* cpuBlockClass = nullptr;
        void* requirementClass = nullptr;
        int   partTypeOffset = -1;
        int   coolerRequirementOffset = -1;
        int   cpuBlockRequirementOffset = -1;
        int   requirementListOffset = -1;

        bool tables = false;    // namesField + usedField
        bool parts = false;     // CPU and motherboard socket fields
        bool coolers = false;   // everything cooler related
    };

    // Current s_names/s_used contents, read directly from the arrays.
    struct SocketTables {
        void* const* names = nullptr;
        const uint8_t* used = nullptr;
        uintptr_t      count = 0;
    };

    // Fails only if the socket tables are missing; the rest is reported and
    // disables the features that need it.
    bool ResolveSocketTargets(const Il2CppApi& api, SocketTargets& out, Logger& log);

    bool ReadSocketTables(const Il2CppApi& api, const SocketTargets& targets, SocketTables& out);

}