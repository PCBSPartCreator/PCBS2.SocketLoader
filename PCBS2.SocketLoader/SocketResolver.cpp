#include "SocketResolver.h"
#include "Log.h"

#include <cstring>

namespace SocketLoader {

    namespace {

        const char kImageName[] = "Assembly-CSharp.dll";

        void* FindImage(const Il2CppApi& api) {
            void* domain = api.domain_get();
            if (!domain)
                return nullptr;

            size_t count = 0;
            void** assemblies = api.domain_get_assemblies(domain, &count);
            if (!assemblies)
                return nullptr;

            for (size_t i = 0; i < count; ++i) {
                void* image = assemblies[i] ? api.assembly_get_image(assemblies[i]) : nullptr;
                const char* name = image ? api.image_get_name(image) : nullptr;
                if (name && std::strcmp(name, kImageName) == 0)
                    return image;
            }
            return nullptr;
        }

        void* FindClass(const Il2CppApi& api, void* image, const char* name, Logger& log) {
            void* klass = api.class_from_name(image, "", name);
            if (!klass)
                log.Logf("[-] Class not found: %s", name);
            return klass;
        }

        // A missing class was already reported by FindClass.
        void* FindField(const Il2CppApi& api, void* klass, const char* className,
            const char* fieldName, Logger& log)
        {
            if (!klass)
                return nullptr;

            void* field = api.class_get_field_from_name(klass, fieldName);
            if (!field)
                log.Logf("[-] Field not found: %s.%s", className, fieldName);
            return field;
        }

        int FieldOffset(const Il2CppApi& api, void* klass, const char* className,
            const char* fieldName, Logger& log)
        {
            void* field = FindField(api, klass, className, fieldName, log);
            if (!field)
                return -1;

            const int offset = api.field_get_offset(field);
            log.Debugf("[*] %s.%s at offset 0x%X", className, fieldName, offset);
            return offset;
        }

    }

    bool ResolveSocketTargets(const Il2CppApi& api, SocketTargets& t, Logger& log) {
        t = SocketTargets();

        t.image = FindImage(api);
        if (!t.image) {
            log.Logf("[-] Image not found: %s", kImageName);
            return false;
        }

        t.cpuSocketExtClass = FindClass(api, t.image, "CpuSocketExt", log);
        t.namesField = FindField(api, t.cpuSocketExtClass, "CpuSocketExt", "s_names", log);
        t.usedField = FindField(api, t.cpuSocketExtClass, "CpuSocketExt", "s_used", log);
        t.tables = t.namesField && t.usedField;
        if (!t.tables) {
            log.Log("[-] Socket tables not found");
            return false;
        }

        t.cpuClass = FindClass(api, t.image, "PartDescCPU", log);
        t.cpuSocketOffset = FieldOffset(api, t.cpuClass, "PartDescCPU", "m_socket", log);
        t.mbClass = FindClass(api, t.image, "PartDescMotherboard", log);
        t.mbSocketOffset = FieldOffset(api, t.mbClass, "PartDescMotherboard", "m_socket", log);
        t.parts = t.cpuSocketOffset >= 0 && t.mbSocketOffset >= 0;

        void* dbClass = FindClass(api, t.image, "PartsDatabase", log);
        t.partsDbInstanceField = FindField(api, dbClass, "PartsDatabase", "s_instance", log);
        if (dbClass) {
            t.getPartsMethod = api.class_get_method_from_name(dbClass, "GetParts", 0);
            if (!t.getPartsMethod)
                log.Log("[-] Method not found: PartsDatabase.GetParts");
        }

        void* partDescClass = FindClass(api, t.image, "PartDesc", log);
        t.partTypeOffset = FieldOffset(api, partDescClass, "PartDesc", "m_type", log);
        t.coolerClass = FindClass(api, t.image, "PartDescCooler", log);
        t.coolerRequirementOffset = FieldOffset(api, t.coolerClass, "PartDescCooler", "m_socket", log);
        t.cpuBlockClass = FindClass(api, t.image, "PartDescCPUBlock", log);
        t.cpuBlockRequirementOffset = FieldOffset(api, t.cpuBlockClass, "PartDescCPUBlock", "m_socket", log);
        t.requirementClass = FindClass(api, t.image, "SocketRequirement", log);
        t.requirementListOffset = FieldOffset(api, t.requirementClass, "SocketRequirement", "m_socket", log);

        t.coolers =
            t.partsDbInstanceField && t.getPartsMethod &&
            t.partTypeOffset >= 0 &&
            t.coolerRequirementOffset >= 0 &&
            t.cpuBlockRequirementOffset >= 0 &&
            t.requirementListOffset >= 0;

        if (!t.parts)
            log.Log("[!] CPU/motherboard targets incomplete; the shop filter keeps stock names");
        if (!t.coolers)
            log.Log("[!] Cooler targets incomplete; cooler compatibility unavailable");

        return true;
    }

    bool ReadSocketTables(const Il2CppApi& api, const SocketTargets& targets, SocketTables& out) {
        out = SocketTables();

        void* names = api.GetStatic(targets.namesField);
        void* used = api.GetStatic(targets.usedField);
        if (!names || !used)
            return false;

        const uintptr_t namesLength = api.array_length(names);
        const uintptr_t usedLength = api.array_length(used);
        if (!Il2CppLayout::ArrayLayoutMatches(names, namesLength) ||
            !Il2CppLayout::ArrayLayoutMatches(used, usedLength))
            return false;

        out.names = Il2CppLayout::ArrayData<void*>(names);
        out.used = Il2CppLayout::ArrayData<uint8_t>(used);
        out.count = namesLength < usedLength ? namesLength : usedLength;
        return out.count > 0;
    }

}