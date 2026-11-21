// Inventory.h - Coordinates product management, stock transactions and file storage
#ifndef INVENTORY_H
#define INVENTORY_H

#include <string>
#include "ProductList.h"
#include "TransactionLog.h"

struct LoadSummary {
    int  products;
    int  transactions;
    int  skippedLines;      // corrupted / invalid / duplicate lines ignored while loading
    bool anyFileFound;
    LoadSummary() : products(0), transactions(0), skippedLines(0), anyFileFound(false) {}
};

class Inventory {
public:
    // Allowed value ranges (used for validation and boundary testing)
    static const int    MAX_ID       = 999999;
    static const int    MAX_QUANTITY = 1000000;
    static const int    MAX_NAME_LEN = 30;
    static const double MAX_PRICE;                 // 1,000,000.00

    explicit Inventory(const std::string& dataDir = "");

    // ---- File handling ----
    LoadSummary load();                            // read products.txt + transactions.txt
    bool        save() const;                      // write both files

    // ---- Field validation (each fills msg on failure) ----
    static bool checkId      (long long id,    std::string& msg);
    static bool checkName    (const std::string& name, std::string& msg);
    static bool checkQuantity(long long qty,   std::string& msg);
    static bool checkPrice   (double price,    std::string& msg);
    static bool checkReorder (long long level, std::string& msg);
    bool        checkNewId   (long long id,    std::string& msg) const;   // range + not duplicate

    // ---- Product management ----
    bool addProduct(long long id, const std::string& name, long long qty,
                    double price, long long reorderLevel, std::string& msg);
    bool updateName        (long long id, const std::string& name,  std::string& msg);
    bool updatePrice       (long long id, double price,             std::string& msg);
    bool updateReorderLevel(long long id, long long level,          std::string& msg);
    bool updateQuantity    (long long id, long long newQty,         std::string& msg);
    bool deleteProduct     (long long id, std::string& msg);
    void sortProducts(SortField field, bool ascending);
    const Product* findProduct(long long id) const;

    // ---- Stock transactions ----
    bool stockIn (long long id, long long qty, std::string& msg);
    bool stockOut(long long id, long long qty, std::string& msg);

    const ProductList&    products()     const { return products_; }
    const TransactionLog& transactions() const { return txns_; }

private:
    ProductList    products_;
    TransactionLog txns_;
    std::string    productFile_;
    std::string    txnFile_;

    void persist(std::string& msg) const;          // save + append a warning on failure
    Product* mutableProduct(long long id, std::string& msg);
};

#endif
