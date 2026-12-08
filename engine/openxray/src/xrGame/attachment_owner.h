////////////////////////////////////////////////////////////////////////////
//	Module 		: attachment_owner.h
//	Created 	: 12.02.2004
//  Modified 	: 12.02.2004
//	Author		: Dmitriy Iassenev
//	Description : Attachment owner
////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string>
#include <vector>
class IRenderVisual;
class CGameObject;
class CAttachableItem;
class CInventoryItem;

class CAttachmentOwner
{
protected:
    xr_vector<shared_str> m_attach_item_sections;
    xr_vector<CAttachableItem*> m_attached_objects;
private:
    struct CstPropVisual {
        std::string section;
        IRenderVisual* visual=nullptr;
        u16 bone=u16(-1);
        Fmatrix offset{},transform{};
    };
    std::vector<CstPropVisual> m_cst_props;
    std::string m_cst_prop_wire;
    IRenderVisual* m_cst_prop_model=nullptr;
    u64 m_cst_prop_epoch=0;
    u32 m_cst_prop_until=0;
    bool cst_prop_permitted(const std::string& section) const;
public:
    std::string cst_props_observe() const;
    bool cst_props_grant(const std::string& wire);
    void cst_props_clear();
    void cst_props_tick();
    void cst_props_render(u32 context_id,IRenderable* root,const char* active);

public:
    virtual CGameObject* cast_game_object() = 0;
    virtual CAttachmentOwner* cast_attachment_owner() { return this; }
public:
    CAttachmentOwner() {}
    virtual ~CAttachmentOwner();
    virtual void reinit();
    virtual void reload(LPCSTR section);
    virtual void net_Destroy();
    virtual void renderable_Render(u32 context_id, IRenderable* root);
    virtual void attach(CInventoryItem* inventory_item);
    virtual void detach(CInventoryItem* inventory_item);
    virtual bool can_attach(const CInventoryItem* inventory_item) const;
    bool attached(const CInventoryItem* inventory_item) const;
    bool attached(shared_str sect_name) const;
    virtual void reattach_items();
    const xr_vector<CAttachableItem*>& attached_objects() const { return (m_attached_objects); }

    CAttachableItem* attachedItem(CLASS_ID clsid) const;
    CAttachableItem* attachedItem(u16 id) const;
    CAttachableItem* attachedItem(shared_str& section) const;
};
