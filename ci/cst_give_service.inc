// Included in the server command handler under the world mutex.
if(op=="NATIVEGIVEWORK"||op=="NATIVEGIVERECEIPT"){
    using cst_native_inventory::number;
    unsigned native,slot,last;
    uint64_t incarnation,scope;
    if(!number(in,native,65534)||!number(in,incarnation,cst_delivery::max_scope)||
       !number(in,scope,cst_delivery::max_scope)||!number(in,slot,256)||
       !number(in,last,cst_delivery::capacity))return "ERR native_give_work";
    const auto now=cst_actor_registry::Clock::now();
    const auto* actor=world.actor_registry.current(id,now);
    const auto participant=world.campaign.player(id);
    if(!actor||!actor->alive||actor->native!=native||actor->incarnation!=incarnation||
       !participant||(slot&&slot!=participant)||(!scope&&slot)||(scope&&!slot))
        return "ERR native_give_identity";
    if(op=="NATIVEGIVERECEIPT"){
        unsigned object;
        std::string name;
        if(!scope||!last||!number(in,object,65534)||!(in>>name)||
           !cst_native_inventory::token(name)||!end(in))return "ERR native_give_receipt";
        const auto grant=world.delivery_peers.find(id);
        const auto* record=world.actor_registry.inventory_record(id,now);
        if(!record||grant==world.delivery_peers.end()||grant->second.binding!=actor->binding||
           grant->second.issued!=last)return "ERR native_give_unissued";
        if(record->at<grant->second.issued_at)return "ERR native_give_stale_inventory";
        const auto before=world.delivery.stage(last);
        const auto result=world.delivery.acknowledge(participant,scope,last,object,name,record->snapshot);
        const auto after=world.delivery.stage(last);
        if(result=="OK NATIVEGIVERECEIPT"&&after>before)
            std::cout<<"[NATIVE GIVE] serial="<<last<<" stage="<<(after==2?"delivered":"debited")<<std::endl;
        return result;
    }
    if(!end(in))return "ERR native_give_work";
    const auto result=world.delivery.work(participant,native,incarnation,scope,last);
    if(result.rfind("NATIVEGIVE",0)==0){
        cst_delivery::Work issued;
        const unsigned serial=cst_delivery::Work::decode(result,issued)?issued.serial:0;
        const auto old=world.delivery_peers.find(id);
        const auto issued_at=serial&&old!=world.delivery_peers.end()&&
            old->second.binding==actor->binding&&old->second.issued==serial?
            old->second.issued_at:now;
        world.delivery_peers[id]={actor->binding,now,result=="NATIVEGIVEIDLE",serial,issued_at};
    }
    return result;
}
