#pragma once

#include "NeoLocalizedText.hpp"
#include "NeoWxUi.hpp"
#include "neodlg/model/DlgDocument.hpp"
#include <wx/listctrl.h>
#include <wx/wx.h>
#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace neodlggui {

struct DialogueHit {
    std::size_t file;
    neodlg::DlgNodeRef node;
    std::optional<neodlg::DlgLinkRef> link;
    std::optional<std::size_t> substring;
    wxString fileName, location, field, original, replacement;
};

class DialogueSearch final : public wxDialog {
    using Node = neodlg::DlgNodeRef;
    using Link = neodlg::DlgLinkRef;
    class Results final : public wxListCtrl {
        const std::vector<DialogueHit>& hits_;
    public:
        Results(wxWindow* parent, const std::vector<DialogueHit>& hits)
            : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_VIRTUAL), hits_(hits) {
            int column = 0;
            for (const auto* name : {"Dialogue", "Node", "Field", "Match", "After replacement"}) {
                AppendColumn(name, wxLIST_FORMAT_LEFT, FromDIP(column < 3 ? 140 : 240));
                ++column;
            }
        }
        wxString OnGetItemText(long row, long column) const override {
            const auto& hit = hits_.at(row);
            switch (column) {
            case 0: return hit.fileName;
            case 1: return hit.location;
            case 2: return hit.field;
            case 3: return hit.original;
            default: return hit.substring ? hit.replacement : wxString{};
            }
        }
    };

    wxTextCtrl *term_, *replacement_;
    wxChoice *scope_, *fields_, *language_, *gender_;
    wxCheckBox *matchCase_, *whole_;
    wxStaticText* status_;
    Results* results_;
    wxButton *go_, *selected_, *all_;
    std::vector<int> languages_{-1,0,1,2,3,4,5,128,129,130,131};
    wxString needle_;
    std::size_t editable_ = 0;
    std::size_t missingTalk_ = 0;
    wxTextCtrl* preview_;
    std::vector<DialogueHit> hits_;

    bool accepts(int id) const {
        const int lang = languages_.at(language_->GetSelection());
        const int gender = gender_->GetSelection();
        return (lang < 0 || id / 2 == lang) && (!gender || id % 2 == gender - 1);
    }

    std::optional<wxString> substitute(const wxString& text) const {
        const wxString haystack = matchCase_->GetValue() ? text : text.Lower();
        const auto word = [](wxUniChar c) { return wxIsalnum(c) || c == '_'; };
        wxString output;
        std::size_t last = 0;
        for (auto pos = haystack.find(needle_); pos != wxString::npos; ) {
            const auto end = pos + needle_.length();
            if (whole_->GetValue() && ((pos && word(haystack[pos - 1])) ||
                (end < haystack.length() && word(haystack[end])))) {
                pos = haystack.find(needle_, pos + 1);
                continue;
            }
            output += text.Mid(last, pos - last) + replacement_->GetValue();
            last = end;
            pos = haystack.find(needle_, end);
        }
        if (!last) return {};
        return output + text.Mid(last);
    }

    void clearResults() {
        results_->SetItemCount(0);
        hits_.clear();
        editable_ = 0;
        missingTalk_ = 0;
        preview_->Clear();
        go_->Disable();
        selected_->Disable();
        all_->Disable();
        status_->SetLabel("Only embedded dialogue text can be replaced. TLK and other fields are read-only.");
    }

    void jump() {
        const long row = results_->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (row < 0) return;
        chosen = hits_.at(row);
        EndModal(wxID_OK);
    }

    void replace(bool all) {
        changes.clear();
        for (long i = 0; i < static_cast<long>(hits_.size()); ++i) {
            const auto& hit = hits_[i];
            if (!hit.substring || hit.original == hit.replacement ||
                (!all && !results_->GetItemState(i, wxLIST_STATE_SELECTED))) continue;
            changes[hit.file].push_back(hit);
        }
        if (changes.empty()) {
            wxui::showMessage(this, "Replace", "Select embedded lines with changes to apply.");
            return;
        }
        std::size_t count = 0;
        for (const auto& group : changes) count += group.second.size();
        if (wxui::confirm(this, "Replace Embedded Text",
            "Change " + std::to_string(count) + " embedded text entries in " + std::to_string(changes.size()) +
            " dialogue(s)? All occurrences in each chosen entry will change.\n\nUndo is separate for each tab. No files or archives will be saved."))
            EndModal(wxID_APPLY);
    }

public:
    std::optional<DialogueHit> chosen;
    std::map<std::size_t, std::vector<DialogueHit>> changes;
    using Collect = std::function<bool(DialogueSearch&, int)>;

    DialogueSearch(wxWindow* parent, bool dark, const wxString& initial, Collect collect)
        : wxDialog(parent, wxID_ANY, "Find and Replace in Dialogues", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
        auto* box = new wxBoxSizer(wxVERTICAL);
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        const int gap = FromDIP(6);
        auto label = [&](const wxString& title) {
            row->Add(new wxStaticText(this, wxID_ANY, title), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
        };
        auto choice = [&](std::initializer_list<const char*> choices) {
            auto* control = new wxChoice(this, wxID_ANY);
            for (auto title : choices) control->Append(title);
            control->SetSelection(0);
            row->Add(control, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
            control->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { clearResults(); });
            return control;
        };
        label("Find");
        term_ = new wxTextCtrl(this, wxID_ANY, initial);
        row->Add(term_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
        label("Replace with");
        replacement_ = new wxTextCtrl(this, wxID_ANY);
        row->Add(replacement_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
        auto* find = new wxButton(this, wxID_FIND, "Find All");
        find->SetDefault();
        row->Add(find);
        box->Add(row, 0, wxEXPAND | wxALL, gap);
        row = new wxBoxSizer(wxHORIZONTAL);
        scope_ = choice({"Current dialogue", "All open dialogues"});
#if !defined(__EMSCRIPTEN__)
        scope_->Append("Module archives...");
#endif
        fields_ = choice({"Text and fields", "Embedded text", "Resolved TLK", "Node and link fields"});
        language_ = choice({"All languages", "English", "French", "German", "Italian", "Spanish",
                            "Polish", "Korean", "Traditional Chinese", "Simplified Chinese", "Japanese"});
        gender_ = choice({"All genders", "Male / neutral", "Female"});
        matchCase_ = new wxCheckBox(this, wxID_ANY, "Match case");
        whole_ = new wxCheckBox(this, wxID_ANY, "Whole words");
        for (auto* check : {matchCase_, whole_}) {
            row->Add(check, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
            check->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { clearResults(); });
        }
        box->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT, gap);
        results_ = new Results(this, hits_);
        box->Add(results_, 1, wxEXPAND | wxALL, gap);
        preview_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(-1, 85)),
                                  wxTE_READONLY | wxTE_MULTILINE);
        box->Add(preview_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, gap);
        results_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent& e) {
            const auto& hit = hits_.at(e.GetIndex());
            wxString detail = hit.fileName + "   " + hit.location + "   " + hit.field + "\n" + hit.original;
            if (hit.substring && hit.original != hit.replacement)
                detail += "\nAfter replacement: " + (hit.replacement.empty() ? wxString("(empty)") : hit.replacement);
            preview_->ChangeValue(detail);
        });
        status_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        box->Add(status_, 0, wxLEFT | wxRIGHT, gap);
        row = new wxBoxSizer(wxHORIZONTAL);
        go_ = new wxButton(this, wxID_ANY, "Go to Node");
        selected_ = new wxButton(this, wxID_ANY, "Replace Selected");
        all_ = new wxButton(this, wxID_ANY, "Replace All Embedded");
        for (auto* button : {go_, selected_, all_}) row->Add(button, 0, wxRIGHT, gap);
        row->AddStretchSpacer();
        row->Add(new wxButton(this, wxID_CANCEL, "Close"));
        box->Add(row, 0, wxEXPAND | wxALL, gap);
        clearResults();
        SetSizer(box);
        SetSize(FromDIP(wxSize(970, 510)));
        wxui::constrainWindowToDisplay(*this);
        CentreOnParent();
        wxui::applyTheme(this, dark);
        for (auto* text : {term_, replacement_})
            text->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { clearResults(); });
        find->Bind(wxEVT_BUTTON, [this, collect](wxCommandEvent&) {
            clearResults();
            needle_ = term_->GetValue();
            if (needle_.empty()) { term_->SetFocus(); return; }
            if (!matchCase_->GetValue()) needle_.MakeLower();
            try {
                if (!collect(*this, scope_->GetSelection())) return;
                results_->SetItemCount(static_cast<long>(hits_.size()));
                if (!hits_.empty()) results_->SetItemState(0, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
                go_->Enable(!hits_.empty());
                all_->Enable(editable_ != 0);
                selected_->Enable(editable_ != 0);
                wxString status = wxString::Format("%zu matching fields, %zu embedded changes. Only embedded text is editable.",
                                                   hits_.size(), editable_);
                if (missingTalk_) status += wxString::Format("  No TLK loaded for %zu dialogue(s).", missingTalk_);
                status_->SetLabel(status);
            } catch (const std::exception& e) { clearResults(); wxui::showError(this, e); }
        });
        go_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { jump(); });
        results_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent& e) {
            chosen = hits_.at(e.GetIndex());
            EndModal(wxID_OK);
        });
        selected_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { replace(false); });
        all_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { replace(true); });
        term_->SetFocus();
        term_->SelectAll();
    }

    bool wantsTalk() const {
        return fields_->GetSelection() == 0 || fields_->GetSelection() == 2;
    }

    void scan(std::size_t file, const wxString& name, const neogff::GffModel& model,
              const neotlk::TlkLookup& talk) {
        using namespace neodlg;
        const DlgDocument doc(model);
        if (!doc.semanticallyEditable()) throw std::runtime_error("Cannot search unsupported dialogue " + wxui::toStd(name));
        const int fields = fields_->GetSelection();
        const bool jade = doc.dialect() == DlgDialect::JadeEmpire;
        if (wantsTalk() && !talk.loaded()) ++missingTalk_;
        const bool femaleTalk = talk.loaded() && neosettings::pathToWx(talk.filename().filename()).CmpNoCase("dialogf.tlk") == 0;
        auto scanNode = [&](Node node, std::optional<Link> incoming = {}) {
            auto match = [&](const wxString& field, const wxString& text,
                             std::optional<std::size_t> sub = {}, std::optional<Link> link = {}) {
                auto changed = substitute(text);
                if (!changed) return;
                if (sub && text != *changed) ++editable_;
                hits_.push_back({file, node, link, sub, name,
                    wxui::toWx(doc.nodeKindName(node.kind) + " " + std::to_string(node.index)),
                    field, text, std::move(*changed)});
            };
            auto scalars = [&](const GffStruct& record, const wxString& prefix) {
                for (const auto& field : record.allFields()) {
                    if (field->fieldtype == FIELD_TYPE_LIST || field->fieldtype == FIELD_TYPE_STRUCT ||
                        field->fieldtype == FIELD_TYPE_VOID || field->GetLabel() == "Text") continue;
                    const auto value = neotlk::decodeTextBytes(field->GetString(), model.textEncoding());
                    if (!value.empty()) match(prefix + wxui::toWx(field->GetLabel()), wxui::toWx(value), {}, incoming);
                }
            };
            if (incoming) {
                const auto label = incoming->owner == DlgLinkOwner::StartingList ? "Start" :
                    incoming->owner == DlgLinkOwner::Entry ? "Entry" : "Reply";
                wxString prefix(label);
                if (incoming->owner != DlgLinkOwner::StartingList)
                    prefix += wxString::Format(" %zu", incoming->ownerIndex);
                scalars(*doc.link(*incoming), prefix + wxString::Format(" / %zu / ", incoming->position + 1));
                return;
            }
            const auto line = doc.text(node);
            if (fields == 0 || fields == 1) {
                for (std::size_t i = 0; i < line.localStrings.size(); ++i) {
                    const auto& value = line.localStrings[i];
                    if (accepts(value.stringid))
                        match(neoloc::languageLabel(value.stringid, !jade),
                              wxui::toWx(decodeGffText(value.GetString(), value.stringid / 2)), i);
                }
            }
            if ((fields == 0 || fields == 2) && talk.loaded() && line.strref != 0xFFFFFFFFu &&
                accepts(static_cast<int>(talk.languageId() * 2) + (femaleTalk ? 1 : 0))) {
                const auto text = &talk == &model.tlk() ? std::optional<std::string>(line.resolvedText)
                    : jade ? talk.resolve(line.strref) : talk.resolveKotor(line.strref);
                if (text) match("TLK " + wxString::Format("%u", line.strref), wxui::toWx(*text));
            }
            if (fields != 0 && fields != 3) return;
            match("Index", wxString::Format("%zu", node.index));
            if (line.strref != 0xFFFFFFFFu) match("StrRef", wxString::Format("%u", line.strref));
            scalars(*doc.node(node), {});
            if (const auto* animations = dynamic_cast<const GffList*>(doc.node(node)->GetFieldByLabel(jade ? "AnimationList" : "AnimList")))
                for (std::size_t i = 0; i < animations->count(); ++i)
                    scalars(*animations->GetStruct(i), wxString::Format("Animation %zu / ", i + 1));
        };
        const auto scanLink = [&](Link link) {
            if (const auto target = doc.targetOf(link)) scanNode(*target, link);
        };
        const bool metadata = fields == 0 || fields == 3;
        if (metadata) for (const auto link : doc.startingLinks()) scanLink(link);
        for (auto kind : {DlgNodeKind::Entry, DlgNodeKind::Reply}) {
            const auto count = doc.nodeCount(kind);
            for (std::size_t i = 0; i < count; ++i) {
                scanNode({kind, i});
                if (metadata) for (const auto link : doc.outgoingLinks({kind, i})) scanLink(link);
            }
        }
    }
};
} // namespace neodlggui
