// Inside the existing CST engine Hook, included by dynamic-world code.
// A preview is a renderable only, not an IGameObject, inventory item or
// ALife entity. It cannot be picked up, saved, traded or duplicated.
struct GroundPreview final: SpatialBase,RenderableBase {
    std::string model;
    explicit GroundPreview(ISpatial_DB& space):SpatialBase(space),RenderableBase(){
        spatial.type=STYPE_RENDERABLE;
    }
    ~GroundPreview() override {spatial_unregister();}
    IRenderable* dcast_Renderable() override{return this;}
    void renderable_Render(u32 context,IRenderable* root) override{
        if(renderable.visual)GEnv.Render->add_Visual(context,root,renderable.visual,renderable.xform);
    }
    bool open(const std::string& mesh,const csce_dynamic::Row& r){
        if(mesh.empty()||!FS.exist("$game_meshes$",mesh.c_str()))return false;
        renderable.visual=GEnv.Render->model_Create(mesh.c_str());
        if(!renderable.visual)return false;
        model=mesh;
        renderable.xform.identity();
        move(r);
        spatial_register();return true;
    }
    void move(const csce_dynamic::Row& r){
        renderable.xform.c.set(r.x,r.y,r.z);
        spatial.sphere.P.set(r.x,r.y,r.z);
        spatial.sphere.R=1.5f;
        spatial_move();
    }
};
csce_world_items::View ground_view;
std::map<std::string,std::unique_ptr<GroundPreview>> ground_previews;
std::set<std::string> ground_failed;
void reset_ground_previews(){
    ground_previews.clear();ground_failed.clear();ground_view.clear();
}
std::string ground_mesh(const std::string& section){
    if(!pSettings||!pSettings->section_exist(section.c_str())||
        !pSettings->line_exist(section.c_str(),"visual"))return {};
    const auto raw=pSettings->r_string(section.c_str(),"visual");
    if(!raw||!*raw)return {};
    std::string mesh(raw);
    if(mesh.size()>160||mesh.find("..")!=std::string::npos||
       mesh.find(':')!=std::string::npos||mesh.front()=='/'||mesh.front()=='\\')return {};
    if(mesh.size()<4||mesh.substr(mesh.size()-4)!=".ogf")mesh+=".ogf";
    return FS.exist("$game_meshes$",mesh.c_str())?mesh:std::string{};
}
csce_dynamic::World ground_local_near(CLevel& level,CActor& actor,const char* map){
    csce_dynamic::World local;local.map=map;local.complete=true;
    for(u32 i=0;i<level.Objects.o_count();++i){
        auto* object=level.Objects.o_get_by_iterator(i);
        auto* game=smart_cast<CGameObject*>(object);
        auto* item=smart_cast<CInventoryItem*>(object);
        if(!game||!item||game->H_Parent()||game->GetTmpPreDestroy()||
            game->getDestroy()||item->m_pInventory||!item->CanTake())continue;
        if(game->Position().distance_to_sqr(actor.Position())>35.f*35.f)continue;
        csce_dynamic::Row row;
        if(local.rows.size()>=csce_dynamic::limit||!dynamic_row(level,object,row)||
           !csce_dynamic::moving(row)){local.complete=false;continue;}
        local.rows.push_back(std::move(row));
    }
    return local;
}
void ground_preview_frame(CLevel& level,CActor& actor,const char* map,
    const csce_dynamic::World& local,const csce_dynamic::Snapshot& host,
    std::chrono::steady_clock::time_point now){
    if(!actor.g_Alive()||!actor.GetSpatialData().space||Device.Paused()){
        reset_ground_previews();return;
    }
    if(ground_view.owner&&(ground_view.owner!=host.host||ground_view.map!=host.world.map||
        host.revision<ground_view.revision))reset_ground_previews();
    // The full census may be partial because of unrelated doors/weather.
    // Prove absence separately within the bounded presentation radius.
    // Windows SDK reserves near as a legacy macro; use a descriptive identifier.
    const auto nearby_items=local.complete?local:ground_local_near(level,actor,map);
    const auto& pos=actor.Position();
    const auto& wanted=ground_view.update(host,nearby_items,pos.x,pos.y,pos.z,now);
    for(auto it=ground_previews.begin();it!=ground_previews.end();)
        if(!wanted.count(it->first))it=ground_previews.erase(it);else ++it;
    for(auto it=ground_failed.begin();it!=ground_failed.end();)
        if(!wanted.count(*it))it=ground_failed.erase(it);else ++it;
    unsigned created=0;
    for(const auto& row:wanted){
        auto found=ground_previews.find(row.first);
        if(found!=ground_previews.end()){found->second->move(row.second);continue;}
        if(ground_failed.count(row.first)||created>=4)continue;
        const auto mesh=ground_mesh(row.second.section);
        if(mesh.empty()){ground_failed.insert(row.first);continue;}
        auto preview=std::make_unique<GroundPreview>(*actor.GetSpatialData().space);
        if(!preview->open(mesh,row.second)){ground_failed.insert(row.first);continue;}
        ground_previews.emplace(row.first,std::move(preview));++created;
    }
    if(created)Msg("[CSCE ground] visual replicas created=%u visible=%u (no pickup)",
        created,static_cast<unsigned>(ground_previews.size()));
}
