#pragma once
#include "BinomialHeap.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

struct Patient {
    int arrival = 0;  // hospital-wide counter, also the patient's unique number
    std::string name;
    int age = 0;
    std::string condition;
    int level = 3;  // 1 = critical ... 5 = non-urgent
};

// Most urgent first. Equal levels are first come, first served, and arrival
// numbers are shared by all departments, so this stays fair after a merge.
struct MoreUrgent {
    bool operator()(const Patient& a, const Patient& b) const {
        return a.level != b.level ? a.level < b.level : a.arrival < b.arrival;
    }
};

using PatientHeap = BinomialHeap<Patient, MoreUrgent>;
using MergeStep = std::function<void(const PatientHeap::Node* winner, const PatientHeap::Node* loser)>;

struct Department {
    std::string name;
    PatientHeap queue;
};

class Hospital {
public:
    const std::vector<Department>& departments() const { return departments_; }
    std::vector<Patient> sortedPatients(int dept) const;

    bool addDepartment(const std::string& name);  // false if the name is taken
    void addPatient(int dept, Patient p);         // assigns the arrival number
    Patient callNext(int dept) { return departments_[dept].queue.extractMin(); }
    void setLevel(int dept, int arrival, int level);
    void removePatient(int dept, int arrival);
    // Moves everyone from `from` into `into`, then removes `from`. Returns the number of tree links.
    int mergeDepartments(int into, int from, const MergeStep& onStep);

    bool save(const std::filesystem::path& file) const;
    bool load(const std::filesystem::path& file);  // false, changing nothing, if the file is missing or damaged
    void loadSample();

private:
    std::vector<Department> departments_;
    int nextArrival_ = 1;

    PatientHeap::Node* findNode(int dept, int arrival);
};
