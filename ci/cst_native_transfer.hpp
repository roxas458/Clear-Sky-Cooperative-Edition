#pragma once
#include "cst_actor_registry.hpp"
// Read-only native item-transfer preflight. The observation is NOT escrow,
// ownership or permission to create/remove a game item. Native serialization,
// both clients' acknowledgements and durable recovery must precede mutation.
namespace cst_native_transfer {
inline std::string preview(const cst_actor_registry::Registry& registry,
    unsigned from,unsigned to,uint64_t from_binding,uint64_t to_binding,
    uint64_t revision,unsigned item,bool close,cst_actor_registry::Clock::time_point now){
    const auto* sender=registry.current(from,now);
    const auto* recipient=registry.current(to,now);
    if(!from||!to||from==to||!sender||!recipient||!sender->alive||!recipient->alive||
        sender->map!=recipient->map||sender->binding!=from_binding||recipient->binding!=to_binding)
        return "ERR native_give_identity";
    if(!close)return "ERR native_give_distance";
    const auto* source=registry.inventory_record(from,now);
    const auto* target=registry.inventory_record(to,now);
    if(!source||!target||!source->snapshot.complete||!target->snapshot.complete||
        !source->snapshot.equipment_observed||!target->snapshot.equipment_observed)
        return "ERR native_give_inventory";
    if(!revision||revision!=source->revision)return "ERR native_give_revision";
    const auto it=source->snapshot.items.find(item);
    if(it==source->snapshot.items.end())return "ERR native_give_item";
    if(source->snapshot.active==item||source->snapshot.outfit==item)return "ERR native_give_equipped";
    const auto& row=it->second;
    std::ostringstream out;
    out<<"NATIVEGIVECHECK 1 "<<to<<' '<<to_binding<<' '<<from_binding<<' '<<revision<<' '<<item<<' '
        <<row.section<<' '<<row.condition;
    return out.str();
}
}
