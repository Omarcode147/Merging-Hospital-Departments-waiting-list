#include "Gui.h"

#include <algorithm>
#include <cfloat>
#include <cstdlib>

static const ImU32 kWhite = IM_COL32(255, 255, 255, 255), kSidebar = IM_COL32(247, 247, 245, 255);
static const ImU32 kHover = IM_COL32(240, 239, 236, 255), kSelected = IM_COL32(232, 231, 227, 255);
static const ImU32 kBorder = IM_COL32(224, 223, 218, 255), kEdge = IM_COL32(176, 174, 167, 255);
static const ImU32 kText = IM_COL32(31, 31, 30, 255), kMuted = IM_COL32(107, 106, 102, 255);
static const ImU32 kDanger = IM_COL32(163, 45, 45, 255);

static const struct { const char* name; ImU32 fill, border, text; } kLevels[] = {
    {"", 0, 0, 0},  // levels start at 1
    {"Critical", IM_COL32(252, 235, 235, 255), IM_COL32(226, 75, 74, 255), IM_COL32(121, 31, 31, 255)},
    {"Very urgent", IM_COL32(250, 238, 218, 255), IM_COL32(186, 117, 23, 255), IM_COL32(99, 56, 6, 255)},
    {"Urgent", kHover, kEdge, kText},
    {"Less urgent", kHover, kEdge, kText},
    {"Non-urgent", kHover, kEdge, kText},
};

static const float kNodeW = 108, kNodeH = 38, kRowH = 84;

// Places a tree with its left edge at x and returns its right edge.
static float layoutTree(HeapView& view, const PatientHeap::Node* node, int parent, float x, float y) {
    const std::size_t index = view.nodes.size();
    view.nodes.push_back({node->value, node->order, parent, {x + kNodeW / 2, y}});
    view.size.y = std::max(view.size.y, y + kNodeH / 2);
    if (!node->child) return x + kNodeW;
    float right = x - 14, lastX = 0;
    for (auto* c = node->child; c; c = c->sibling) {
        const std::size_t child = view.nodes.size();
        right = layoutTree(view, c, static_cast<int>(index), right + 14, y + kRowH);
        lastX = view.nodes[child].pos.x;
    }
    view.nodes[index].pos.x = (view.nodes[index + 1].pos.x + lastX) / 2;  // centred over its children
    return right;
}

// Adds a heap to the right of whatever the view already holds.
static void layoutHeap(HeapView& view, const PatientHeap& heap) {
    float x = view.size.x > 0 ? view.size.x + 80 : 0;
    for (auto* r = heap.roots(); r; r = r->sibling) {
        view.size.x = layoutTree(view, r, -1, x, 24 + kNodeH / 2);
        x = view.size.x + 40;
    }
}

Gui::Gui(std::filesystem::path dataFile, float scale) : dataFile_(std::move(dataFile)), scale_(scale) {
    applyStyle();
    if (!hospital_.load(dataFile_)) {
        std::error_code ignored;  // keep a damaged file, because the next save would replace it
        std::filesystem::rename(dataFile_, dataFile_.string() + ".bak", ignored);
        hospital_.loadSample();
    }
    changed(false);
}

void Gui::changed(bool save) {
    view_ = {};
    sorted_.clear();
    if (!hospital_.departments().empty()) {
        layoutHeap(view_, hospital_.departments()[selected_].queue);
        sorted_ = hospital_.sortedPatients(selected_);
    }
    if (save) saveFailed_ = !hospital_.save(dataFile_);
}

void Gui::open(const char* dialog, const Patient& p) {
    opening_ = dialog;
    form_ = p;
    error_.clear();
    name_[0] = age_[0] = condition_[0] = 0;
}

void Gui::startMerge(int from) {
    const auto& depts = hospital_.departments();
    const std::string into = depts[selected_].name, other = depts[from].name;
    HeapView before;
    layoutHeap(before, depts[selected_].queue);
    layoutHeap(before, depts[from].queue);
    before.caption = "Two separate heaps: " + into + " on the left, " + other + " on the right.";
    mergeTitle_ = "Merging " + other + " into " + into;
    mergeSteps_ = {before};
    mergeStep_ = 0;

    // The real merge runs now. Each step is copied so it can be shown slowly.
    const PatientHeap& target = depts[selected_].queue;
    const int links = hospital_.mergeDepartments(selected_, from, [&](const auto* winner, const auto* loser) {
        HeapView step;
        layoutHeap(step, target);
        step.caption = "Put the trees in one row, smallest first.";
        if (winner) {
            const std::string k = std::to_string(loser->order), next = std::to_string(winner->order);
            step.caption = "B" + k + " + B" + k + " = B" + next + ". " + winner->value.name + " is ahead of " +
                           loser->value.name + ", so stays on top.";
            step.winner = winner->value.arrival;
            step.loser = loser->value.arrival;
        }
        mergeSteps_.push_back(step);
    });
    if (from < selected_) --selected_;  // the departments after it moved up by one
    changed();
    mergeSteps_.back().caption +=
        "\nDone. Patients: " + std::to_string(sorted_.size()) + ". Links: " + std::to_string(links) + ".";
}

void Gui::applyStyle() {
    auto load = [&](const char* file, float size) {
        static const ImWchar letters[] = {0x20, 0x24F, 0x370, 0x52F, 0};  // Latin, Greek and Cyrillic
        ImFontConfig config;
        config.GlyphOffset.y = -s(1);  // Segoe UI sits low in its line
        return ImGui::GetIO().Fonts->AddFontFromFileTTF(file, s(size), &config, letters);
    };
    body_ = load("C:\\Windows\\Fonts\\segoeui.ttf", 17);
    small_ = load("C:\\Windows\\Fonts\\segoeui.ttf", 15);
    title_ = load("C:\\Windows\\Fonts\\seguisb.ttf", 24);

    ImGui::StyleColorsLight();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowPadding = {24, 20};
    st.FramePadding = {14, 8};
    st.CellPadding = {10, 9};
    st.FrameRounding = 8;
    st.FrameBorderSize = 1;
    st.WindowBorderSize = 0;
    st.ScaleAllSizes(scale_);
    const std::pair<ImGuiCol, ImU32> colors[] = {
        {ImGuiCol_Text, kText},          {ImGuiCol_WindowBg, kWhite},      {ImGuiCol_PopupBg, kWhite},
        {ImGuiCol_FrameBg, kWhite},      {ImGuiCol_Border, kBorder},       {ImGuiCol_Separator, kBorder},
        {ImGuiCol_Button, kWhite},       {ImGuiCol_ButtonHovered, kHover}, {ImGuiCol_ButtonActive, kSelected},
        {ImGuiCol_HeaderHovered, kHover}, {ImGuiCol_HeaderActive, kHover}, {ImGuiCol_TableBorderLight, kBorder}};
    for (const auto& [slot, color] : colors) st.Colors[slot] = ImGui::ColorConvertU32ToFloat4(color);
}

void Gui::text(const std::string& text, ImFont* font, ImU32 color) {
    ImGui::PushFont(font);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

bool Gui::button(const std::string& label, bool primary, float width) {
    if (!primary) return ImGui::Button(label.c_str(), {width, 0});
    ImGui::PushStyleColor(ImGuiCol_Button, kText);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kMuted);
    ImGui::PushStyleColor(ImGuiCol_Text, kWhite);
    const bool clicked = ImGui::Button(label.c_str(), {width, 0});
    ImGui::PopStyleColor(3);
    return clicked;
}

// Moves the cursor so that buttons with these labels end at the right edge.
void Gui::alignRight(const std::string& labels, int buttons) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const float width = ImGui::CalcTextSize(labels.c_str()).x + buttons * st.FramePadding.x * 2 +
                        (buttons - 1) * st.ItemSpacing.x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width);
}

void Gui::draw() {
    ImGui::PushFont(body_);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("main", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, kSidebar);
    ImGui::BeginChild("sidebar", {s(220), 0}, ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleColor();
    drawSidebar();
    ImGui::EndChild();
    ImGui::SameLine(0, 0);
    ImGui::BeginChild("content", {0, 0}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    if (!mergeSteps_.empty()) drawMerge();
    else if (!hospital_.departments().empty()) drawMain();
    ImGui::EndChild();

    drawDialogs();
    ImGui::End();
    ImGui::PopFont();
}

void Gui::drawSidebar() {
    text("Departments", small_, kMuted);
    ImGui::PushStyleColor(ImGuiCol_Button, kSidebar);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0, 0.5f});
    const auto& depts = hospital_.departments();
    for (int i = 0; i < static_cast<int>(depts.size()); ++i) {
        ImGui::PushStyleColor(ImGuiCol_Button, i == selected_ ? kSelected : kSidebar);
        const std::string label = std::to_string(depts[i].queue.size()) + "   " + depts[i].name;
        if (button(label + "##" + std::to_string(i), false, -FLT_MIN)) {
            selected_ = i;
            mergeSteps_.clear();
            changed(false);
        }
        ImGui::PopStyleColor();
    }
    if (button("+  Add department", false, -FLT_MIN)) open("department");
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

void Gui::drawMain() {
    const float top = ImGui::GetCursorPosY();
    text(hospital_.departments()[selected_].name, title_, kText);
    ImGui::SetCursorPosY(top);
    const std::string toggle = listView_ ? "Show heap" : "Show list";
    alignRight(toggle + "Merge+ Add patient", 3);
    if (button(toggle)) listView_ = !listView_;
    ImGui::SameLine();
    if (button("Merge")) open("merge");
    ImGui::SameLine();
    if (button("+ Add patient")) open("patient");

    ImGui::Dummy({0, s(8)});
    const ImVec2 area{ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - s(70)};
    if (listView_) drawList(area);
    else drawHeap(view_, area);
    drawFooter();
}

void Gui::drawMerge() {
    const bool last = mergeStep_ + 1 == mergeSteps_.size();
    const float top = ImGui::GetCursorPosY();
    text(mergeTitle_, title_, kText);
    text(std::to_string(mergeStep_ + 1) + " of " + std::to_string(mergeSteps_.size()), small_, kMuted);
    text(mergeSteps_[mergeStep_].caption, body_, kText);
    drawHeap(mergeSteps_[mergeStep_], ImGui::GetContentRegionAvail());

    ImGui::SetCursorPosY(top);
    alignRight(last ? "Done" : "Next stepSkip", last ? 1 : 2);
    if (last && button("Done", true)) mergeSteps_.clear();
    if (last) return;
    if (button("Next step", true)) ++mergeStep_;
    ImGui::SameLine();
    if (button("Skip")) mergeStep_ = mergeSteps_.size() - 1;
}

void Gui::drawHeap(const HeapView& view, ImVec2 size) {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Centred, and shrunk to fit if needed
    const float z = std::min({scale_, size.x / std::max(view.size.x, 1.0f), size.y / std::max(view.size.y, 1.0f)});
    const ImVec2 corner{origin.x + (size.x - view.size.x * z) / 2, origin.y + (size.y - view.size.y * z) / 2};
    auto at = [&](ImVec2 p) { return ImVec2{corner.x + p.x * z, corner.y + p.y * z}; };
    auto label = [&](ImVec2 c, float fontSize, ImU32 color, const std::string& t) {
        const float width = std::min(body_->CalcTextSizeA(fontSize, FLT_MAX, 0, t.c_str()).x, (kNodeW - 16) * z);
        const ImVec4 clip{c.x - width / 2, c.y - fontSize, c.x + width / 2 + 1, c.y + fontSize};
        dl->AddText(body_, fontSize, {clip.x, c.y - fontSize * 0.55f}, color, t.c_str(), nullptr, 0, &clip);
    };

    if (view.nodes.empty()) label(at({0, 0}), s(17), kMuted, "Empty");
    for (const auto& n : view.nodes) {
        const float thickness = (n.patient.arrival == view.loser ? 3.0f : 1.2f) * z;
        if (n.parent >= 0) dl->AddLine(at(view.nodes[n.parent].pos), at(n.pos), kEdge, thickness);
    }
    for (const auto& n : view.nodes) {
        const auto& style = kLevels[n.patient.level];
        const ImVec2 c = at(n.pos), half{kNodeW / 2 * z, kNodeH / 2 * z};
        const ImVec2 min{c.x - half.x, c.y - half.y}, max{c.x + half.x, c.y + half.y};
        ImGui::SetCursorScreenPos(min);
        ImGui::PushID(n.patient.arrival);
        if (ImGui::InvisibleButton("node", {half.x * 2, half.y * 2}) && mergeSteps_.empty()) open("patient", n.patient);
        ImGui::PopID();
        const bool linked = n.patient.arrival == view.winner || n.patient.arrival == view.loser;
        dl->AddRectFilled(min, max, style.fill, half.y);
        dl->AddRect(min, max, style.border, half.y, 0, (linked || ImGui::IsItemHovered() ? 2.5f : 1.2f) * z);
        // When names would be too small to read, show a large level number instead.
        const std::string level = std::to_string(n.patient.level);
        if (z < 0.6f * scale_) label(c, 30 * z, style.text, level);
        else label(c, 15 * z, style.text, level + " \xC2\xB7 " + n.patient.name);
        if (n.parent < 0) label({c.x, min.y - s(10)}, s(13), kMuted, "B" + std::to_string(n.order));
    }
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy(size);
}

void Gui::drawList(ImVec2 size) {
    if (!ImGui::BeginTable("list", 5, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, size)) return;
    for (const char* heading : {"Arrival", "Name", "Age", "Condition", "Triage level"}) {
        ImGui::TableNextColumn();
        text(heading, small_, kMuted);
    }
    for (const Patient& p : sorted_) {
        ImGui::TableNextColumn();
        const std::string number = "#" + std::to_string(p.arrival);
        if (ImGui::Selectable(number.c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) open("patient", p);
        const std::string level = std::to_string(p.level) + " \xC2\xB7 " + kLevels[p.level].name;
        for (const std::string& cell : {p.name, std::to_string(p.age), p.condition, level}) {
            ImGui::TableNextColumn();
            text(cell, body_, kLevels[p.level].text);
        }
    }
    ImGui::EndTable();
}

void Gui::drawFooter() {
    ImGui::Separator();
    const float top = ImGui::GetCursorPosY();
    if (saveFailed_) text("Couldn't save patients.txt", small_, kDanger);
    else text(std::to_string(sorted_.size()) + " waiting", small_, kMuted);
    if (sorted_.empty()) return;
    const Patient& next = sorted_.front();
    text("Next: " + next.name + ", " + kLevels[next.level].name, body_, kLevels[next.level].text);
    ImGui::SetCursorPosY(top + s(6));
    alignRight("Call patient", 1);
    if (button("Call patient", true)) {
        hospital_.callNext(selected_);
        changed();
    }
}

bool Gui::beginDialog(const char* id, const std::string& heading) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({s(380), 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, s(12));
    const bool isOpen = ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();
    if (isOpen) text(heading, title_, kText);
    return isOpen;
}

void Gui::field(const char* label, char* buf, std::size_t size) {
    text(label, small_, kMuted);
    ImGui::SetNextItemWidth(-FLT_MIN);
    // Start in the name field, and go back to it if Enter didn't close the dialog.
    const bool restart = ImGui::IsWindowAppearing() || ImGui::IsKeyPressed(ImGuiKey_Enter);
    if (buf == name_ && restart) ImGui::SetKeyboardFocusHere();
    ImGui::InputText((std::string("##") + label).c_str(), buf, size);
}

void Gui::levelPicker() {
    text(std::string("Triage level: ") + kLevels[form_.level].name, small_, kMuted);
    const float width = (ImGui::GetContentRegionAvail().x - 4 * ImGui::GetStyle().ItemSpacing.x) / 5;
    for (int i = 1; i <= 5; ++i) {
        if (i > 1) ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, i == form_.level ? kLevels[i].fill : kWhite);
        ImGui::PushStyleColor(ImGuiCol_Border, i == form_.level ? kLevels[i].border : kBorder);
        if (button(std::to_string(i), false, width)) form_.level = i;
        ImGui::PopStyleColor(2);
    }
}

// Shows any error, then Cancel and an action button. True if the action was chosen.
bool Gui::cancelOr(const char* action) {
    text(error_, body_, kDanger);
    const float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    if (button("Cancel", false, width) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
    ImGui::SameLine();
    return button(action, true, width) || ImGui::IsKeyPressed(ImGuiKey_Enter);
}

void Gui::submitPatient() {
    const std::string age = age_;
    const bool validAge = !age.empty() && age.find_first_not_of("0123456789") == std::string::npos;
    if (form_.arrival) {
        hospital_.setLevel(selected_, form_.arrival, form_.level);
    } else if (!name_[0] || !validAge || std::atoi(age_) > 130) {
        error_ = "Enter a name, and an age from 0 to 130";
        return;
    } else {
        hospital_.addPatient(selected_, {0, name_, std::atoi(age_), condition_, form_.level});
    }
    changed();
    ImGui::CloseCurrentPopup();
}

void Gui::drawDialogs() {
    if (opening_) ImGui::OpenPopup(std::exchange(opening_, nullptr));
    const auto& depts = hospital_.departments();

    if (beginDialog("department", "Add department")) {
        field("Name", name_, sizeof name_);
        if (cancelOr("Add")) {
            if (name_[0] && hospital_.addDepartment(name_)) {
                selected_ = static_cast<int>(depts.size()) - 1;
                mergeSteps_.clear();
                changed();
                ImGui::CloseCurrentPopup();
            } else {
                error_ = "Enter a name that isn't already used";
            }
        }
        ImGui::EndPopup();
    }

    const bool editing = form_.arrival != 0;
    if (beginDialog("patient", editing ? form_.name : "Add patient")) {
        if (editing) {
            text(form_.condition + "\nAge " + std::to_string(form_.age), body_, kMuted);
        } else {
            field("Name", name_, sizeof name_);
            field("Age", age_, sizeof age_);
            field("Condition", condition_, sizeof condition_);
        }
        levelPicker();
        if (cancelOr(editing ? "Save" : "Add")) submitPatient();
        if (editing && button("Remove patient", false, -FLT_MIN)) {
            hospital_.removePatient(selected_, form_.arrival);
            changed();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (beginDialog("merge", "Merge departments")) {
        text("Choose a department to move into " + depts[selected_].name + ".", body_, kMuted);
        int from = -1;
        for (int i = 0; i < static_cast<int>(depts.size()); ++i)
            if (i != selected_ && button(depts[i].name + "##" + std::to_string(i), false, -FLT_MIN)) from = i;
        if (button("Cancel", false, -FLT_MIN) || from >= 0) ImGui::CloseCurrentPopup();
        if (from >= 0) startMerge(from);
        ImGui::EndPopup();
    }
}
