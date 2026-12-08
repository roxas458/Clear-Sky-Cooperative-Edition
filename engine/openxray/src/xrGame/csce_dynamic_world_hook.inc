// Included inside the Windows CST hook, after describe_interaction.
InterEnable dynamic_enable=nullptr;
WorldSubmit dynamic_submit=nullptr;
Status dynamic_read=nullptr;
csce_dynamic::Snapshot dynamic_view;
csce_dynamic::Report dynamic_report;
csce_dynamic::DoorEvidence dynamic_door_evidence;
csce_environment::EffectGate effect_gate;
std::chrono::steady_clock::time_point next_dynamic{};
std::string dynamic_hud;
bool dynamic_fx=false; // visual WFX is opt-in until campaign scripts are tested
uint64_t dynamic_seen_fx=0;
unsigned dynamic_fx_host=0;
void reset_dynamic_view(){
    reset_ground_previews();dynamic_door_evidence.clear();
    dynamic_view={};dynamic_report={};dynamic_hud.clear();next_dynamic={};
    dynamic_seen_fx=0;dynamic_fx_host=0;effect_gate.clear();
}
bool dynamic_row(CLevel& level,IGameObject* object,csce_dynamic::Row& row){
    auto* game=smart_cast<CGameObject*>(object);
    if(!game||game->H_Parent()||game->GetTmpPreDestroy()||game->getDestroy()||
       game->ID()==u16(-1))return false;
    csce_inter::Object base;
    if(describe_interaction(object,base)){
        row=csce_dynamic::convert(base);
        if(auto* box=smart_cast<CInventoryBox*>(object)){
            std::vector<std::string> sections;
            bool known=box->m_items.size()<=65535;
            if(known)for(const auto id:box->m_items){
                auto* item=smart_cast<CInventoryItem*>(level.Objects.net_Find(id));
                if(!item||!item->object().cNameSect().c_str()||
                   !csce_dynamic::token(item->object().cNameSect().c_str())){
                    known=false;break;
                }
                sections.emplace_back(item->object().cNameSect().c_str());
            }
            if(known)row.manifest=csce_dynamic::fingerprint(std::move(sections));
        }
        return csce_dynamic::valid(row);
    }
    auto* item=smart_cast<CInventoryItem*>(object);
    if(!item||item->m_pInventory||!item->CanTake())return false;
    const auto section=game->cNameSect(),name=game->cName();
    if(!section.c_str()||!name.c_str())return false;
    row.id=unsigned(game->ID())+1;
    row.kind=smart_cast<CArtefact*>(object)?"artefact":"ground";
    row.section=section.c_str();row.name=name.c_str();
    const auto story=game->story_id();
    if(story!=ALife::_STORY_ID(-1))row.story=uint64_t(story)+1;
    const auto& p=game->Position();row.x=p.x;row.y=p.y;row.z=p.z;
    row.count=1;row.phase=item->GetCondition();
    return csce_dynamic::valid(row);
}
#include "csce_ground_preview.inc"
csce_dynamic::World capture_dynamic(CLevel& level,const char* map){
    csce_dynamic::World result;result.map=map;result.complete=true;
    if(g_pGamePersistent){
        auto& weather=g_pGamePersistent->Environment();
        const auto cycle=weather.CurrentCycleName;
        if(cycle.c_str()&&csce_dynamic::token(cycle.c_str()))result.cycle=cycle.c_str();
        const float factor=level.GetEnvironmentTimeFactor();
        if(csce_dynamic::bounded(factor,0,1000))result.factor=factor;
        if(weather.IsWFXPlaying()){
            const auto effect=weather.GetWeather();
            if(effect.c_str()&&csce_dynamic::token(effect.c_str())&&
               csce_dynamic::bounded(weather.wfx_time,0,86400)){
                result.effect=effect.c_str();result.remaining=weather.wfx_time;
            }else result.complete=false;
        }
    }
    auto less=[](const csce_dynamic::Row& a,const csce_dynamic::Row& b){
        auto priority=[](const csce_dynamic::Row& r){return r.kind=="ground"?2:r.kind=="artefact"?1:0;};
        const auto pa=priority(a),pb=priority(b);return pa==pb?a.id<b.id:pa<pb;
    };
    csce_engine_opt::BoundedBest<csce_dynamic::Row,decltype(less)> best(result.rows,csce_dynamic::limit,less);
    for(u32 i=0;i<level.Objects.o_count();++i){
        auto* object=level.Objects.o_get_by_iterator(i);
        if(!object)continue;
        csce_dynamic::Row row;
        if(dynamic_row(level,object,row))best.add(std::move(row));
        else if(auto* game=smart_cast<CGameObject*>(object)){
            // Mark invalid relevant native rows as incomplete. Ordinary
            // unrelated entities, inventory children and non-door physics
            // objects are not part of this loaded-world census.
            if(!game->H_Parent()&&!game->GetTmpPreDestroy()&&!game->getDestroy()&&
               (smart_cast<CCustomZone*>(object)||smart_cast<CInventoryBox*>(object)||
                (smart_cast<CInventoryItem*>(object)&&smart_cast<CInventoryItem*>(object)->CanTake()&&
                 !smart_cast<CInventoryItem*>(object)->m_pInventory)))result.complete=false;
        }
    }
    if(best.finish())result.complete=false;
    return result;
}
void dynamic_apply_fx(const csce_dynamic::Snapshot& snapshot,const csce_dynamic::World& local){
    if(!dynamic_fx||!weather_sync||!g_pGamePersistent||Device.Paused())return;
    if(dynamic_fx_host!=snapshot.host){dynamic_seen_fx=0;dynamic_fx_host=snapshot.host;}
    if(!csce_dynamic::may_start_effect(snapshot,local,dynamic_seen_fx))return;
    auto& env=g_pGamePersistent->Environment();
    const shared_str name(snapshot.world.effect.c_str());
    const auto effect=env.WeatherFXs.find(name);
    if(effect==env.WeatherFXs.end()||effect->second.size()<4||!env.CurrentWeather||
       env.CurrentWeather->size()<2||!env.Current[0]||!env.Current[1]||
       env.IsWFXPlaying()||!env.CurrentCycleName.size())return;
    for(const auto* descriptor:effect->second)if(!descriptor)return;
    const float game_time=env.GetGameTime();
    if(!std::isfinite(game_time)||!std::isfinite(env.Current[0]->exec_time)||
       !std::isfinite(env.Current[1]->exec_time)||
       std::abs(env.Current[1]->exec_time-game_time)<.1f||
       std::abs(env.Current[1]->exec_time-env.Current[0]->exec_time)<.1f)return;
    const float remaining=csce_dynamic::remaining_at_read(snapshot);
    // Reject implausible durations for this locally installed effect.
    float maximum=0;
    for(const auto* descriptor:effect->second)
        if(std::isfinite(descriptor->exec_time_loaded))
            maximum=std::max(maximum,descriptor->exec_time_loaded);
    if(remaining>maximum+60.f*local.factor)return;
    // Never force-stop an independently started local effect or invoke
    // emission gameplay scripts. Attempt once per host effect epoch.
    dynamic_seen_fx=snapshot.fx_epoch;
    if(env.StartWeatherFXFromTime(name,remaining))
        Msg("[CSCE Dynamic] Host visual weather FX started: %s",name.c_str());
}
unsigned dynamic_apply_doors(CLevel& level,CActor& actor,const csce_dynamic::World& local,
                             const csce_dynamic::Snapshot& host,
                             csce_dynamic::Clock::time_point now){
    if(!doors_enabled){dynamic_door_evidence.clear();return 0;}
    const bool fresh=dynamic_door_evidence.observe(host,local.map,now);
    if(!fresh)return 0;
    if(!actor.g_Alive()||actor.IsTalking()||actor.IsTrading()||Device.Paused())return 0;
    csce_dynamic::Index here(local),remote(host.world);
    unsigned applied=0,different=0,unmatched=0,protected_count=0,waiting=0,unsafe=0;
    for(const auto& row:remote.unique){
        const auto& h=*row.second;
        if(h.kind!="door")continue;
        const auto l=here.unique.find(row.first);
        if(l==here.unique.end()||!csce_dynamic::compatible(*l->second,h)){++unmatched;continue;}
        const auto& entry=*l->second;
        if(!csce_dynamic::differs(entry,h))continue;
        ++different;
        if(h.story||h.state||entry.story||entry.state){++protected_count;continue;}
        if(!dynamic_door_evidence.allows(entry,h,now)){++waiting;continue;}
        if(applied>=8){++waiting;continue;}
        auto* object=level.Objects.net_Find(u16(entry.id-1));
        auto* door=smart_cast<CPhysicObject*>(object);
        if(!door||door->getDestroy()||door->Position().distance_to_sqr(actor.Position())<4.f||
           !door->Local()){++unsafe;continue;}
        csce_inter::Object current;
        if(!describe_interaction(object,current)){++unsafe;continue;}
        const auto check=csce_dynamic::convert(current);
        if(check.id!=entry.id||!dynamic_door_evidence.consume(check,h,now)){++unsafe;continue;}
        door->anim_time_set(h.phase);++applied;
    }
    static csce_dynamic::Clock::time_point logged{};
    if((different||unmatched)&&
       (logged==csce_dynamic::Clock::time_point{}||now-logged>=std::chrono::seconds(3))){
        logged=now;
        Msg("[CSCE Dynamic doors] different=%u applied=%u unmatched=%u protected=%u waiting=%u unsafe=%u",
            different,applied,unmatched,protected_count,waiting,unsafe);
    }
    return applied;
}
void dynamic_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now){
    if(!interactions_enabled||!dynamic_enable||!dynamic_submit||!dynamic_read||!world_role||now<next_dynamic)return;
    next_dynamic=now+std::chrono::milliseconds(1500);
    csce_engine_opt::Measure measure(perf_dynamic);
    const int role=world_role();
    if(!role||!dynamic_enable()){reset_dynamic_view();next_dynamic=now+std::chrono::milliseconds(1500);return;}
    const auto local=capture_dynamic(level,map);
    if(role==2){
        const auto scan=csce_dynamic::scan(local);
        if(!scan.empty())dynamic_submit(scan.c_str());
    }
    auto& buffer=dynamic_scratch.get(csce_dynamic::capacity);
    csce_dynamic::Snapshot snapshot;
    if(dynamic_read(buffer.data(),static_cast<unsigned>(buffer.size()))<=0||
       !csce_dynamic::parse(buffer.data(),snapshot)||!snapshot.host||snapshot.world.map!=map){
        reset_ground_previews();
        dynamic_view={};dynamic_report={};dynamic_door_evidence.clear();effect_gate.clear();dynamic_hud=" | Dynamic: waiting";return;
    }
    dynamic_report=csce_dynamic::compare(local,snapshot.world);
    if(role==1)ground_preview_frame(level,actor,map,local,snapshot,now);
    else reset_ground_previews();
    if(role==1){
        if(snapshot.revision!=dynamic_view.revision&&effect_gate.accept(snapshot))
            dynamic_apply_fx(snapshot,local);
        const auto corrected=dynamic_apply_doors(level,actor,local,snapshot,now);
        if(corrected)Msg("[CSCE Dynamic] Applied %u confirmed paused door poses",corrected);
    }else dynamic_door_evidence.clear();
    const auto& r=dynamic_report;
    dynamic_hud=" | World "+std::to_string(snapshot.world.rows.size())+" objects / "+
        std::to_string(r.different)+" differ";
    if(!r.complete)dynamic_hud+=" partial";
    const auto zones=csce_environment::compare_zones(local,snapshot.world);
    dynamic_hud+=" | zones "+std::to_string(zones.matched)+"/"+std::to_string(zones.observed)+
        " differ "+std::to_string(zones.different)+" uncertain "+std::to_string(zones.ambiguous+zones.unmatched);
    dynamic_hud+=" | items "+std::to_string(r.ground)+" artefacts "+std::to_string(r.artefacts)+
        " boxes "+std::to_string(r.boxes)+" unknown contents "+std::to_string(r.unknown_boxes);
    dynamic_hud+=" | ground previews "+std::to_string(ground_previews.size());
    if(snapshot.world.effect!="-")dynamic_hud+=" | Weather FX: "+snapshot.world.effect;
    dynamic_view=std::move(snapshot);
}
void dynamic_console(const char* args){
    const std::string cmd=args?args:"";
    if(cmd=="fx on"){dynamic_fx=true;Msg("[CSCE Dynamic] Experimental visual weather FX enabled");return;}
    if(cmd=="fx off"){dynamic_fx=false;Msg("[CSCE Dynamic] New remote FX starts disabled");return;}
    if(cmd.empty()||cmd=="help"){
        Msg("[CSCE Dynamic] status | events | fx on | fx off");
        Msg("[CSCE Dynamic] Object census is not a full shared world. Weather FX is visual only, opt-in.");
        return;
    }
    if(!dynamic_view.host){Msg("[CSCE Dynamic] Waiting for a fresh host snapshot");return;}
    if(cmd=="events"){
        for(const auto& e:dynamic_view.events)
            Msg("[CSCE Dynamic] #%llu %s %s %s",static_cast<unsigned long long>(e.seq),
                e.type.c_str(),e.kind.c_str(),e.name.c_str());
        return;
    }
    if(cmd!="status"){Msg("[CSCE Dynamic] Unknown command; use help");return;}
    const auto& r=dynamic_report;const auto& w=dynamic_view.world;
    Msg("[CSCE Dynamic] map=%s zones=%u doors=%u boxes=%u artefacts=%u ground=%u",
        w.map.c_str(),r.zones,r.doors,r.boxes,r.artefacts,r.ground);
    Msg("[CSCE Dynamic] matched=%u different=%u ambiguous=%u missing=%u extra=%u unknown_boxes=%u complete=%u",
        r.matched,r.different,r.ambiguous,r.missing,r.extra,r.unknown_boxes,r.complete?1u:0u);
    Msg("[CSCE Dynamic] cycle=%s effect=%s remaining=%.1f visual_sync=%d",
        w.cycle.c_str(),w.effect.c_str(),csce_dynamic::remaining_at_read(dynamic_view),dynamic_fx?1:0);
}
