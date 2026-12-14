#pragma once
// A binomial min-heap: a list of heap-ordered binomial trees, at most one of
// each order, sorted by increasing order. A tree of order k has 2^k nodes, so
// n items need at most log2(n)+1 trees. That is why merging is O(log n).

#include <cstddef>
#include <utility>

template <class T, class Less>
class BinomialHeap {
public:
    struct Node {
        T value;
        int order = 0;
        Node* parent = nullptr;
        Node* child = nullptr;    // highest-order child first
        Node* sibling = nullptr;  // next root, or next child of the same parent
    };

    BinomialHeap() = default;
    BinomialHeap(BinomialHeap&& o) noexcept { *this = std::move(o); }
    BinomialHeap& operator=(BinomialHeap&& o) noexcept {
        std::swap(head_, o.head_);
        std::swap(size_, o.size_);
        return *this;
    }
    ~BinomialHeap() { destroy(head_); }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    const Node* roots() const { return head_; }

    // O(log n): the minimum is always one of the roots.
    const Node* min() const {
        const Node* best = head_;
        for (const Node* r = head_; r; r = r->sibling)
            if (less_(r->value, best->value)) best = r;
        return best;
    }

    // O(log n): merge with a heap that holds one item.
    void insert(T value) {
        BinomialHeap one;
        one.head_ = new Node{std::move(value)};
        one.size_ = 1;
        merge(one);
    }

    // O(log n): remove and return the minimum. The heap must not be empty.
    T extractMin() { return removeRoot(const_cast<Node*>(min())); }

    // O(log n): move every item of `other` into this heap and leave it empty.
    // Returns how many trees were linked. onStep(winner, loser) runs after the
    // root lists are joined (both null), then after each link.
    template <class OnStep = void (*)(const Node*, const Node*)>
    int merge(BinomialHeap& other, OnStep onStep = [](const Node*, const Node*) {}) {
        if (this == &other) return 0;
        head_ = joinByOrder(head_, other.head_);
        size_ += other.size_;
        other.head_ = nullptr;
        other.size_ = 0;
        int links = 0;
        Node* prev = nullptr;
        onStep(prev, prev);
        if (!head_) return 0;
        Node* cur = head_;
        while (Node* next = cur->sibling) {
            const bool sameOrder = cur->order == next->order;
            const bool threeInARow = next->sibling && next->sibling->order == cur->order;
            if (!sameOrder || threeInARow) {  // like a carry: link the last two of three
                prev = cur;
                cur = next;
                continue;
            }
            Node* loser = next;
            if (less_(next->value, cur->value)) {
                (prev ? prev->sibling : head_) = next;
                loser = cur;
                cur = next;
            } else {
                cur->sibling = next->sibling;
            }
            link(loser, cur);
            ++links;
            onStep(cur, loser);
        }
        return links;
    }

    // O(n): the heap is only ordered by priority, so a lookup visits every node.
    template <class Pred>
    Node* find(Pred pred) { return findIn(head_, pred); }

    // O(log n): call after making node->value smaller.
    void decreased(Node* node) { bubbleUp(node, false); }

    // O(log n): remove any node.
    T erase(Node* node) { return removeRoot(bubbleUp(node, true)); }

private:
    Node* head_ = nullptr;
    std::size_t size_ = 0;
    Less less_{};

    static void destroy(Node* n) {
        while (n) {
            Node* next = n->sibling;
            destroy(n->child);
            delete n;
            n = next;
        }
    }

    static Node* joinByOrder(Node* a, Node* b) {
        Node* head = nullptr;
        Node** tail = &head;
        while (a && b) {
            Node*& smaller = b->order < a->order ? b : a;
            *tail = smaller;
            tail = &smaller->sibling;
            smaller = smaller->sibling;
        }
        *tail = a ? a : b;
        return head;
    }

    static void link(Node* child, Node* parent) {
        child->parent = parent;
        child->sibling = parent->child;
        parent->child = child;
        ++parent->order;
    }

    Node* bubbleUp(Node* n, bool toRoot) {
        while (n->parent && (toRoot || less_(n->value, n->parent->value))) {
            std::swap(n->value, n->parent->value);
            n = n->parent;
        }
        return n;
    }

    T removeRoot(Node* root) {
        Node** at = &head_;
        while (*at != root) at = &(*at)->sibling;
        *at = root->sibling;

        // The children of a B_k root are B_(k-1)..B_0. Reversed, they are a heap.
        BinomialHeap rest;
        rest.size_ = (std::size_t{1} << root->order) - 1;
        size_ -= rest.size_ + 1;
        for (Node* c = root->child; c;) {
            Node* next = c->sibling;
            c->parent = nullptr;
            c->sibling = rest.head_;
            rest.head_ = c;
            c = next;
        }
        T value = std::move(root->value);
        delete root;
        merge(rest);
        return value;
    }

    template <class Pred>
    static Node* findIn(Node* n, Pred& pred) {
        for (; n; n = n->sibling) {
            if (pred(n->value)) return n;
            if (Node* hit = findIn(n->child, pred)) return hit;
        }
        return nullptr;
    }
};
