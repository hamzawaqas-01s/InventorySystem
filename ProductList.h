// ProductList.h - Singly linked list of products with searching and sorting
#ifndef PRODUCTLIST_H
#define PRODUCTLIST_H

#include <string>
#include <vector>
#include "Product.h"

enum SortField { SORT_BY_ID = 1, SORT_BY_NAME = 2, SORT_BY_QUANTITY = 3 };

class ProductList {
public:
    ProductList();
    ~ProductList();

    // ---- Data-structure operations (singly linked list) ----
    bool insert(const Product& p);          // append at tail; false if ID already exists
    bool remove(int id);                    // unlink + delete node; false if not found
    Product*       findById(int id);        // plain lookup (used by business logic)
    const Product* findById(int id) const;
    int  size() const;
    bool empty() const;
    void clear();
    const ProductNode* head() const;        // read-only traversal
    std::vector<const Product*> toVector() const;

    // ---- Searching algorithms ----
    // Linear search on the linked list. O(n). 'comparisons' reports the work done.
    const Product* linearSearchById(int id, int& comparisons) const;
    // Binary search on a sorted array of pointers built from the list. O(log n)
    // search (after an O(n log n) merge sort of the index array).
    const Product* binarySearchById(int id, int& comparisons) const;
    // Case-insensitive substring search on the name. O(n * m).
    std::vector<const Product*> searchByName(const std::string& keyword) const;

    // ---- Sorting algorithm ----
    // Stable merge sort performed directly on the linked list (nodes are relinked).
    void sort(SortField field, bool ascending);

private:
    ProductNode* head_;
    ProductNode* tail_;
    int          count_;

    ProductList(const ProductList&);             // non-copyable
    ProductList& operator=(const ProductList&);

    static int          compare(const Product& a, const Product& b, SortField f);
    static ProductNode* splitList(ProductNode* head);   // returns 2nd half
    static ProductNode* mergeLists(ProductNode* a, ProductNode* b, SortField f, bool asc);
    static ProductNode* mergeSortList(ProductNode* head, SortField f, bool asc);
    static void mergeSortArray(std::vector<const Product*>& a,
                               std::vector<const Product*>& tmp, int lo, int hi);
};

#endif
