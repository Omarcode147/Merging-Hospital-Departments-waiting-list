#include "Hospital.h"

#include <algorithm>
#include <fstream>
#include <iomanip>

static void collect(const PatientHeap::Node* n, std::vector<Patient>& out) {
    for (; n; n = n->sibling) {
        out.push_back(n->value);
        collect(n->child, out);
    }
}

std::vector<Patient> Hospital::sortedPatients(int dept) const {
    std::vector<Patient> out;
    collect(departments_[dept].queue.roots(), out);
    std::sort(out.begin(), out.end(), MoreUrgent{});
    return out;
}

PatientHeap::Node* Hospital::findNode(int dept, int arrival) {
    return departments_[dept].queue.find([&](const Patient& p) { return p.arrival == arrival; });
}

bool Hospital::addDepartment(const std::string& name) {
    for (const Department& d : departments_)
        if (d.name == name) return false;
    departments_.push_back({name, {}});
    return true;
}

void Hospital::addPatient(int dept, Patient p) {
    p.arrival = nextArrival_++;
    departments_[dept].queue.insert(std::move(p));
}

void Hospital::setLevel(int dept, int arrival, int level) {
    PatientHeap& queue = departments_[dept].queue;
    PatientHeap::Node* node = findNode(dept, arrival);
    if (!node) return;
    if (level <= node->value.level) {
        node->value.level = level;
        queue.decreased(node);
    } else {  // a less urgent key could break the order below, so reinsert instead
        Patient p = queue.erase(node);
        p.level = level;
        queue.insert(std::move(p));
    }
}

void Hospital::removePatient(int dept, int arrival) {
    if (auto* node = findNode(dept, arrival)) departments_[dept].queue.erase(node);
}

int Hospital::mergeDepartments(int into, int from, const MergeStep& onStep) {
    if (into == from) return 0;
    const int links = departments_[into].queue.merge(departments_[from].queue, onStep);
    departments_.erase(departments_.begin() + from);
    return links;
}

// The file holds each department's name and patient count, then one patient per line.
bool Hospital::save(const std::filesystem::path& file) const {
    std::filesystem::path temp = file;
    temp += ".tmp";  // written first, so a failed save never damages the old file
    std::ofstream out(temp);
    for (std::size_t d = 0; d < departments_.size(); ++d) {
        out << std::quoted(departments_[d].name) << ' ' << departments_[d].queue.size() << '\n';
        for (const Patient& p : sortedPatients(static_cast<int>(d)))
            out << "  " << p.arrival << ' ' << std::quoted(p.name) << ' ' << p.age << ' ' << std::quoted(p.condition)
                << ' ' << p.level << '\n';
    }
    out.close();
    std::error_code err;
    if (out) std::filesystem::rename(temp, file, err);
    return out && !err;
}

bool Hospital::load(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) return false;
    Hospital loaded;
    std::string name;
    int patients = 0;
    while (in >> std::quoted(name)) {
        if (!(in >> patients) || !loaded.addDepartment(name)) return false;
        for (; patients > 0; --patients) {
            Patient p;
            in >> p.arrival >> std::quoted(p.name) >> p.age >> std::quoted(p.condition) >> p.level;
            if (!in || p.level < 1 || p.level > 5) return false;
            loaded.nextArrival_ = std::max(loaded.nextArrival_, p.arrival + 1);
            loaded.departments_.back().queue.insert(std::move(p));
        }
    }
    *this = std::move(loaded);
    return true;
}

void Hospital::loadSample() {
    for (const char* name : {"ER", "Cardiology", "Pediatrics"}) addDepartment(name);
    const std::pair<int, Patient> sample[] = {
        {0, {0, "Adam", 34, "Deep cut on arm", 2}},      {1, {0, "Mona", 61, "Chest pain", 2}},
        {0, {0, "Lina", 22, "Sprained ankle", 4}},       {2, {0, "Yusuf", 6, "High fever", 2}},
        {0, {0, "Sara", 47, "Severe bleeding", 1}},      {2, {0, "Hana", 9, "Earache", 4}},
        {1, {0, "Karim", 55, "Irregular heartbeat", 3}}, {0, {0, "Nour", 29, "Broken wrist", 3}},
        {2, {0, "Ziad", 3, "Trouble breathing", 1}},     {2, {0, "Salma", 11, "Stomach pain", 3}},
        {1, {0, "Tarek", 70, "Heart attack", 1}},        {2, {0, "Omar", 8, "Rash", 5}},
        {0, {0, "Rami", 40, "Head injury", 2}},          {2, {0, "Laila", 5, "Persistent cough", 3}},
    };
    for (const auto& [dept, patient] : sample) addPatient(dept, patient);
}
