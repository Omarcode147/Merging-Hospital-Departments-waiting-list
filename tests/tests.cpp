// Plain checks with no test framework. Built and run by: build.bat test
#include "../src/Hospital.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <set>

#define CHECK(x) \
    do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

struct IntLess { bool operator()(int a, int b) const { return a < b; } };
using Heap = BinomialHeap<int, IntLess>;

std::size_t checkTree(const Heap::Node* n) {
    std::size_t count = 1;
    int expected = n->order - 1;
    for (auto* c = n->child; c; c = c->sibling, --expected) {
        CHECK(c->parent == n);
        CHECK(c->order == expected);
        CHECK(c->value >= n->value);
        count += checkTree(c);
    }
    CHECK(expected == -1);
    CHECK(count == std::size_t{1} << n->order);
    return count;
}

void checkHeap(const Heap& h, const std::multiset<int>& model) {
    std::size_t count = 0;
    int last = -1;
    for (auto* r = h.roots(); r; r = r->sibling) {
        CHECK(!r->parent);
        CHECK(r->order > last);
        last = r->order;
        count += checkTree(r);
    }
    CHECK(count == h.size() && count == model.size());
    CHECK(h.empty() ? h.min() == nullptr : h.min()->value == *model.begin());
}

void randomOperations() {
    std::mt19937 rng(7);
    Heap h[2];
    std::multiset<int> m[2];
    for (int i = 0; i < 60000; ++i) {
        const int k = rng() % 2;
        const int op = rng() % 100;
        if (op < 50) {
            const int v = rng() % 500;
            h[k].insert(v);
            m[k].insert(v);
        } else if (op < 70 && !h[k].empty()) {
            CHECK(h[k].extractMin() == *m[k].begin());
            m[k].erase(m[k].begin());
        } else if (op < 98 && !h[k].empty()) {
            const int v = *std::next(m[k].begin(), rng() % m[k].size());
            auto* node = h[k].find([&](int x) { return x == v; });
            CHECK(node);
            m[k].erase(m[k].find(v));
            if (op < 84) {
                CHECK(h[k].erase(node) == v);
            } else {
                node->value = v - int(rng() % 100);
                m[k].insert(node->value);
                h[k].decreased(node);
            }
        } else if (op == 99) {
            h[k].merge(h[1 - k]);
            m[k].insert(m[1 - k].begin(), m[1 - k].end());
            m[1 - k].clear();
        }
        checkHeap(h[0], m[0]);
        checkHeap(h[1], m[1]);
    }
}

void mergeSizes() {
    for (int a = 0; a < 40; ++a)
        for (int b = 0; b < 40; ++b) {
            Heap x, y;
            std::multiset<int> m;
            for (int i = 0; i < a; ++i) x.insert(i * 2), m.insert(i * 2);
            for (int i = 0; i < b; ++i) y.insert(i * 3), m.insert(i * 3);
            int steps = 0;
            const int links = x.merge(y, [&](auto*, auto*) { ++steps; });
            CHECK(steps == links + 1);
            CHECK(y.empty());
            // Each link removes one tree, like a carry in binary addition.
            auto bits = [](int n) { return __builtin_popcount(n); };
            CHECK(links == bits(a) + bits(b) - bits(a + b));
            checkHeap(x, m);
        }
    Heap self;
    self.insert(1);
    CHECK(self.merge(self) == 0 && self.size() == 1);
}

Patient patient(const char* name, int level) {
    Patient p;
    p.name = name;
    p.level = level;
    return p;
}

void hospitalRules() {
    Hospital h;
    CHECK(h.addDepartment("ER") && h.addDepartment("Cardiology") && h.addDepartment("Kids"));
    CHECK(!h.addDepartment("ER"));
    h.addPatient(1, patient("first", 2));
    h.addPatient(0, patient("second", 2));
    h.addPatient(1, patient("third", 2));
    h.addPatient(0, patient("urgent", 1));
    h.addPatient(0, patient("worse", 5));
    h.addPatient(0, patient("better", 1));
    h.setLevel(0, 5, 1);
    h.setLevel(0, 6, 4);
    CHECK(h.sortedPatients(0).back().name == "better");

    // 4 + 2 patients is 100 + 010 in binary: no carries, so no links.
    CHECK(h.mergeDepartments(0, 1, [](auto*, auto*) {}) == 0);
    CHECK(h.departments().size() == 2 && h.departments()[1].name == "Kids");
    for (const char* name : {"urgent", "worse", "first", "second", "third", "better"})
        CHECK(h.callNext(0).name == name);
    CHECK(h.departments()[0].queue.empty());
}

void saveAndLoad() {
    const std::filesystem::path file = std::filesystem::temp_directory_path() / "hospital_queue_test.txt";
    Hospital a;
    a.addDepartment("ER \"north\" wing");
    a.addDepartment("Empty");
    a.addPatient(0, {0, "Zo\xC3\xAB \"Z\" Smith, Jr\\", 30, "", 2});
    a.addPatient(0, {0, "B", 5, "cut, deep", 1});
    CHECK(a.save(file) && a.save(file));

    Hospital b;
    CHECK(b.load(file) && b.departments().size() == 2);
    CHECK(b.departments()[0].name == a.departments()[0].name && b.departments()[1].queue.empty());
    const auto x = a.sortedPatients(0), y = b.sortedPatients(0);
    CHECK(y.size() == 2);
    for (int i = 0; i < 2; ++i)
        CHECK(x[i].arrival == y[i].arrival && x[i].name == y[i].name && x[i].age == y[i].age &&
              x[i].condition == y[i].condition && x[i].level == y[i].level);
    b.addPatient(1, patient("C", 3));
    CHECK(b.sortedPatients(1)[0].arrival == 3);

    // Damaged files are refused and change nothing.
    for (const char* bad : {"\"ER\" 2\n 1 \"Only one\" 20 \"x\" 2\n", "\"ER\" 1\n 1 \"Bad level\" 20 \"x\" 9\n", "\"ER\" oops"}) {
        std::ofstream(file) << bad;
        CHECK(!b.load(file) && b.departments().size() == 2);
    }
    std::filesystem::remove(file);
    CHECK(!b.load(file));
}

int main() {
    randomOperations();
    mergeSizes();
    hospitalRules();
    saveAndLoad();
    std::puts("All tests passed");
}
