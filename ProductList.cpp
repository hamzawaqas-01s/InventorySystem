// ProductList.cpp - Linked list, searching and sorting implementation
#include "ProductList.h"
#include "InputUtils.h"

ProductList::ProductList() : head_(0), tail_(0), count_(0) {}
ProductList::~ProductList() { clear(); }

void ProductList::clear() {
    while (head_) {
        ProductNode* next = head_->next;
        delete head_;
        head_ = next;
    }
    tail_ = 0;
    count_ = 0;
}

int  ProductList::size()  const { return count_; }
bool ProductList::empty() const { return count_ == 0; }
const ProductNode* ProductList::head() const { return head_; }

bool ProductList::insert(const Product& p) {
    if (findById(p.id)) return false;                 // duplicate ID
    ProductNode* node = new ProductNode(p);
    if (!head_) head_ = tail_ = node;
    else { tail_->next = node; tail_ = node; }        // O(1) append via tail pointer
    ++count_;
    return true;
}

bool ProductList::remove(int id) {
    ProductNode* prev = 0;
    ProductNode* cur  = head_;
    while (cur && cur->data.id != id) { prev = cur; cur = cur->next; }
    if (!cur) return false;
    if (prev) prev->next = cur->next; else head_ = cur->next;
    if (cur == tail_) tail_ = prev;
    delete cur;
    --count_;
    return true;
}

Product* ProductList::findById(int id) {
    for (ProductNode* n = head_; n; n = n->next)
        if (n->data.id == id) return &n->data;
    return 0;
}

const Product* ProductList::findById(int id) const {
    for (const ProductNode* n = head_; n; n = n->next)
        if (n->data.id == id) return &n->data;
    return 0;
}

std::vector<const Product*> ProductList::toVector() const {
    std::vector<const Product*> v;
    for (const ProductNode* n = head_; n; n = n->next) v.push_back(&n->data);
    return v;
}

// ===================== SEARCHING =====================

const Product* ProductList::linearSearchById(int id, int& comparisons) const {
    comparisons = 0;
    for (const ProductNode* n = head_; n; n = n->next) {
        ++comparisons;
        if (n->data.id == id) return &n->data;
    }
    return 0;
}

void ProductList::mergeSortArray(std::vector<const Product*>& a,
                                 std::vector<const Product*>& tmp, int lo, int hi) {
    if (lo >= hi) return;
    int mid = lo + (hi - lo) / 2;
    mergeSortArray(a, tmp, lo, mid);
    mergeSortArray(a, tmp, mid + 1, hi);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi)
        tmp[k++] = (a[i]->id <= a[j]->id) ? a[i++] : a[j++];
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (k = lo; k <= hi; ++k) a[k] = tmp[k];
}

const Product* ProductList::binarySearchById(int id, int& comparisons) const {
    comparisons = 0;
    std::vector<const Product*> index = toVector();          // array view of the list
    if (index.empty()) return 0;
    std::vector<const Product*> tmp(index.size());
    mergeSortArray(index, tmp, 0, (int)index.size() - 1);    // binary search needs sorted data

    int lo = 0, hi = (int)index.size() - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        ++comparisons;
        if (index[mid]->id == id)      return index[mid];
        else if (index[mid]->id < id)  lo = mid + 1;
        else                           hi = mid - 1;
    }
    return 0;
}

std::vector<const Product*> ProductList::searchByName(const std::string& keyword) const {
    std::vector<const Product*> result;
    std::string key = InputUtils::toLower(InputUtils::trim(keyword));
    if (key.empty()) return result;
    for (const ProductNode* n = head_; n; n = n->next)
        if (InputUtils::toLower(n->data.name).find(key) != std::string::npos)
            result.push_back(&n->data);
    return result;
}

// ===================== SORTING (merge sort on linked list) =====================

int ProductList::compare(const Product& a, const Product& b, SortField f) {
    switch (f) {
        case SORT_BY_ID:       return (a.id < b.id) ? -1 : (a.id > b.id ? 1 : 0);
        case SORT_BY_QUANTITY: return (a.quantity < b.quantity) ? -1 : (a.quantity > b.quantity ? 1 : 0);
        case SORT_BY_NAME: {
            std::string x = InputUtils::toLower(a.name), y = InputUtils::toLower(b.name);
            return x.compare(y) < 0 ? -1 : (x.compare(y) > 0 ? 1 : 0);
        }
    }
    return 0;
}

ProductNode* ProductList::splitList(ProductNode* head) {
    ProductNode* slow = head;
    ProductNode* fast = head->next;
    while (fast && fast->next) { slow = slow->next; fast = fast->next->next; }
    ProductNode* second = slow->next;
    slow->next = 0;                                   // cut the list in two
    return second;
}

ProductNode* ProductList::mergeLists(ProductNode* a, ProductNode* b, SortField f, bool asc) {
    Product blank;
    ProductNode dummy(blank);
    ProductNode* tail = &dummy;
    while (a && b) {
        int c = compare(a->data, b->data, f);
        if (!asc) c = -c;
        if (c <= 0) { tail->next = a; a = a->next; }  // '<=' keeps the sort stable
        else        { tail->next = b; b = b->next; }
        tail = tail->next;
    }
    tail->next = a ? a : b;
    return dummy.next;
}

ProductNode* ProductList::mergeSortList(ProductNode* head, SortField f, bool asc) {
    if (!head || !head->next) return head;
    ProductNode* second = splitList(head);
    head   = mergeSortList(head,   f, asc);
    second = mergeSortList(second, f, asc);
    return mergeLists(head, second, f, asc);
}

void ProductList::sort(SortFie+ld field, bool ascending) {
    head_ = mergeSortList(head_, field, ascending);
    tail_ = head_;                                    // re-find the tail after relinking
    while (tail_ && tail_->next) tail_ = tail_->next;
}
