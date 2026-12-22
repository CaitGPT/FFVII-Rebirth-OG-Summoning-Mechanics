// OG Summoning Mechanics: a game object that may be gone by the time it is used again.
#pragma once

#include <Unreal/UObject.hpp>
#include <Unreal/UObjectArray.hpp>

#include <cstdint>
#include <cstring>

namespace OGSM
{
    // Null once the object is gone or being destroyed. The game's object table is asked by index, through a copy of the
    // object's header (flags, index, class, name, outer): memory the game may have freed is not read until the table says
    // the object is still in it.
    class ObjectRef
    {
        RC::Unreal::UObject* raw = nullptr;
        alignas(16) uint8_t header[0x30]{};

      public:
        void Set(void* object)
        {
            raw = static_cast<RC::Unreal::UObject*>(object);
            if (raw) std::memcpy(header, raw, sizeof(header));
        }
        void* Get() const
        {
            using namespace RC::Unreal;
            if (!raw) return nullptr;
            FUObjectItem* item = reinterpret_cast<UObject*>(const_cast<uint8_t*>(header))->GetObjectItem();
            if (!item || !UObjectArray::IsValid(item, false) || item->GetUObject() != raw) return nullptr;
            // The game hands out freed memory and table entries again: the class, name and outer must be the same too.
            return std::memcmp(header + 0x10, reinterpret_cast<const uint8_t*>(raw) + 0x10, 0x18) == 0 ? raw : nullptr;
        }
    };
}
