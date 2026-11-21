// Product.h - Product record and the node used by the product linked list
#ifndef PRODUCT_H
#define PRODUCT_H

#include <string>

// One product record stored in the inventory.
struct Product {
    int         id;            // unique product ID (1 .. 999999)
    std::string name;          // product name (1 .. 30 characters)
    int         quantity;      // units currently in stock
    double      price;         // unit price
    int         reorderLevel;  // low-stock threshold

    Product() : id(0), quantity(0), price(0.0), reorderLevel(0) {}
    Product(int i, const std::string& n, int q, double p, int r)
        : id(i), name(n), quantity(q), price(p), reorderLevel(r) {}

    bool isOutOfStock() const { return quantity == 0; }
    // A product is "low stock" when quantity is at or below its reorder level.
    bool isLowStock()   const { return quantity <= reorderLevel; }
};

// Node of the singly linked list that stores all products.
struct ProductNode {
    Product      data;
    ProductNode* next;
    explicit ProductNode(const Product& p) : data(p), next(0) {}
};

#endif
