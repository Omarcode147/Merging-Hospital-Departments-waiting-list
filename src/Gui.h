#pragma once
#include "Hospital.h"
#include "imgui.h"

#include <string>
#include <vector>

// A drawable copy of one or two heaps, measured before scaling to the window.
struct HeapView {
    struct Node {
        Patient patient;
        int order;   // k of the tree Bk below this node
        int parent;  // index into nodes, or -1 for a root
        ImVec2 pos;
    };
    std::vector<Node> nodes;
    ImVec2 size{0, 0};
    std::string caption;        // merge steps only
    int winner = 0, loser = 0;  // arrival numbers of the two roots just linked
};

class Gui {
public:
    Gui(std::filesystem::path dataFile, float scale);
    void draw();

private:
    Hospital hospital_;
    std::filesystem::path dataFile_;
    bool saveFailed_ = false;
    float scale_;
    ImFont *body_, *small_, *title_;

    int selected_ = 0;  // department
    bool listView_ = false;
    HeapView view_;                     // the selected department
    std::vector<Patient> sorted_;       // the same patients in calling order
    std::vector<HeapView> mergeSteps_;  // not empty while a merge is being shown
    std::size_t mergeStep_ = 0;
    std::string mergeTitle_;

    const char* opening_ = nullptr;  // dialog to open this frame
    Patient form_;                   // arrival is 0 for a new patient
    char name_[64] = "", age_[4] = "", condition_[96] = "";
    std::string error_;

    float s(float v) const { return v * scale_; }
    void applyStyle();
    void changed(bool save = true);  // rebuild what is shown, and save
    void open(const char* dialog, const Patient& p = {});
    void startMerge(int from);
    void submitPatient();

    void drawSidebar();
    void drawMain();
    void drawMerge();
    void drawHeap(const HeapView& view, ImVec2 size);
    void drawList(ImVec2 size);
    void drawFooter();
    void drawDialogs();

    void text(const std::string& text, ImFont* font, ImU32 color);
    bool button(const std::string& label, bool primary = false, float width = 0);
    void alignRight(const std::string& labels, int buttons);
    bool beginDialog(const char* id, const std::string& heading);
    void field(const char* label, char* buf, std::size_t size);
    void levelPicker();
    bool cancelOr(const char* action);
};
