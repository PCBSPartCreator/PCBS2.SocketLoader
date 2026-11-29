#include "Il2CppApi.h"
#include "Log.h"

namespace SocketLoader {

    bool Il2CppApi::Resolve(HMODULE mod, Logger& log) {
        struct Export {
            const char* name;
            void** slot;
            bool        required;
        };

#define SL_EXPORT(fn, required) { "il2cpp_" #fn, reinterpret_cast<void**>(&fn), required }
        const Export exports[] = {
            SL_EXPORT(domain_get, true),
            SL_EXPORT(domain_get_assemblies, true),
            SL_EXPORT(assembly_get_image, true),
            SL_EXPORT(image_get_name, true),
            SL_EXPORT(class_from_name, true),
            SL_EXPORT(class_get_field_from_name, true),
            SL_EXPORT(class_get_method_from_name, true),
            SL_EXPORT(class_get_element_class, true),
            SL_EXPORT(field_get_offset, true),
            SL_EXPORT(field_static_get_value, true),
            SL_EXPORT(field_static_set_value, true),
            SL_EXPORT(array_new, true),
            SL_EXPORT(array_length, true),
            SL_EXPORT(string_new, true),
            SL_EXPORT(runtime_class_init, false),
            SL_EXPORT(gc_wbarrier_set_field, false),
        };
#undef SL_EXPORT

        int missing = 0;
        for (const Export& e : exports) {
            *e.slot = mod ? reinterpret_cast<void*>(GetProcAddress(mod, e.name)) : nullptr;
            if (*e.slot)
                continue;

            if (e.required) {
                log.Logf("[-] IL2CPP export missing: %s", e.name);
                ++missing;
            }
            else {
                log.Logf("[!] Optional IL2CPP export missing: %s", e.name);
            }
        }

        if (missing > 0) {
            log.Logf("[-] IL2CPP API incomplete: %d export(s) missing", missing);
            return false;
        }

        log.Log("[+] IL2CPP API loaded");
        return true;
    }

}