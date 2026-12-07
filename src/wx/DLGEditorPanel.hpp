#pragma once
#include "NeoModulePanel.hpp"
#include <neoshared/ResourceDocument.hpp>
#include <gff/AppModel.hpp>
namespace neodlg::ui {
inline constexpr unsigned kEditorApiVersion=3;
struct ConversationPreviewRequest {
    neoshared::ResourceDocument source;
    neoshared::ResourceResolverFactory resources;
    std::filesystem::path talkTable;
    // Physical EntryList/ReplyList index, if a node is selected.
    std::optional<std::pair<bool,std::size_t>> selectedNode;
};
using ConversationPreviewHandler=std::function<void(ConversationPreviewRequest)>;
class DLGEditorPanel : public neomodules::Panel {
public:
    using Panel::Panel;
    virtual bool openFile(const std::filesystem::path& path)=0;
    virtual bool openResource(neoshared::ResourceDocument resource,neoshared::ResourceResolverFactory resources={})=0;
    virtual bool saveActiveAs(const std::filesystem::path& path)=0;
    virtual bool activateResource(const std::string& identity)=0;
    virtual std::size_t documentCount() const=0;
    virtual bool applyPending()=0;
    virtual neogff::GffModel* activeModel()=0;
    virtual void refreshActiveDocument()=0;
    // The host owns the walkthrough. Standalone NeoDLG exposes no preview UI.
    virtual void setConversationPreviewHandler(ConversationPreviewHandler)=0;
    virtual void selectConversationNode(bool reply,std::size_t index)=0;
};
DLGEditorPanel* createEditorPanel(wxWindow* parent, neomodules::Context context={});
} // namespace neodlg::ui
