#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace SocketLoader {

    class Logger;

    // Raw IL2CPP object layout (x64), checked once here instead of trusting
    // offsets scattered through the code.
    namespace Il2CppLayout {

        struct ObjectHeader {
            void* klass;
            void* monitor;
        };

        struct ArrayHeader {
            ObjectHeader object;
            void* bounds;
            uintptr_t maxLength;
        };

        struct StringHeader {
            ObjectHeader object;
            int32_t length;
            uint16_t firstChar;
        };

        static_assert(sizeof(void*) == 8, "PCBS2.SocketLoader requires x64");
        static_assert(sizeof(ObjectHeader) == 0x10, "Unexpected IL2CPP object header");
        static_assert(sizeof(ArrayHeader) == 0x20, "Unexpected IL2CPP array header");
        static_assert(offsetof(StringHeader, length) == 0x10, "Unexpected IL2CPP string length offset");
        static_assert(offsetof(StringHeader, firstChar) == 0x14, "Unexpected IL2CPP string data offset");

        inline void* ObjectClass(const void* object) {
            return object ? static_cast<const ObjectHeader*>(object)->klass : nullptr;
        }

        template<typename T>
        inline T* ArrayData(const void* array) {
            return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(array) + sizeof(ArrayHeader));
        }

        // The header length has to agree with il2cpp_array_length before the
        // elements are touched directly.
        inline bool ArrayLayoutMatches(const void* array, uintptr_t apiLength) {
            return array && ObjectClass(array) &&
                static_cast<const ArrayHeader*>(array)->maxLength == apiLength;
        }

        inline int32_t StringLength(const void* str) {
            return str ? static_cast<const StringHeader*>(str)->length : -1;
        }

        inline const uint16_t* StringChars(const void* str) {
            return &static_cast<const StringHeader*>(str)->firstChar;
        }

        // MethodInfo starts with the native method pointer.
        inline void* MethodPointer(const void* methodInfo) {
            return methodInfo ? *static_cast<void* const*>(methodInfo) : nullptr;
        }

        template<typename T>
        inline T ReadField(const void* object, int offset) {
            return *reinterpret_cast<const T*>(reinterpret_cast<uintptr_t>(object) + static_cast<uintptr_t>(offset));
        }

        // ASCII case-insensitive; names with other characters never match.
        inline bool SameAsciiName(const void* str, const std::string& name) {
            const int32_t len = StringLength(str);
            if (len < 0 || static_cast<size_t>(len) != name.size())
                return false;

            const uint16_t* chars = StringChars(str);
            for (int32_t i = 0; i < len; ++i) {
                unsigned a = chars[i];
                unsigned b = static_cast<unsigned char>(name[static_cast<size_t>(i)]);
                if (a > 127 || b > 127)
                    return false;
                if (a >= 'A' && a <= 'Z') a += 32;
                if (b >= 'A' && b <= 'Z') b += 32;
                if (a != b)
                    return false;
            }
            return true;
        }

    }

    struct Il2CppApi {
        void* (*domain_get)() = nullptr;
        void** (*domain_get_assemblies)(void* domain, size_t* size) = nullptr;
        void* (*assembly_get_image)(void* assembly) = nullptr;
        const char* (*image_get_name)(void* image) = nullptr;
        void* (*class_from_name)(void* image, const char* ns, const char* name) = nullptr;
        void* (*class_get_field_from_name)(void* klass, const char* name) = nullptr;
        void* (*class_get_method_from_name)(void* klass, const char* name, int argc) = nullptr;
        void* (*class_get_element_class)(void* klass) = nullptr;
        int         (*field_get_offset)(void* field) = nullptr;
        void        (*field_static_get_value)(void* field, void* value) = nullptr;
        void        (*field_static_set_value)(void* field, void* value) = nullptr;
        void* (*array_new)(void* elementClass, uintptr_t count) = nullptr;
        uintptr_t(*array_length)(void* array) = nullptr;
        void* (*string_new)(const char* utf8) = nullptr;

        // Optional
        void        (*runtime_class_init)(void* klass) = nullptr;
        void        (*gc_wbarrier_set_field)(void* obj, void** slot, void* value) = nullptr;

        bool Resolve(HMODULE gameAssembly, Logger& log);

        void* GetStatic(void* field) const {
            void* value = nullptr;
            field_static_get_value(field, &value);
            return value;
        }

        // Stores a managed reference inside a managed object. Goes through the
        // GC write barrier when the game exports it.
        void SetRef(void* owner, void** slot, void* value) const {
            if (gc_wbarrier_set_field)
                gc_wbarrier_set_field(owner, slot, value);
            else
                *slot = value;
        }
    };

}