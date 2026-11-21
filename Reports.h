// Reports.h - Console tables and inventory reports
#ifndef REPORTS_H
#define REPORTS_H

#include <vector>
#include "Inventory.h"

namespace Reports {
    void printProducts(const std::vector<const Product*>& items);   // generic product table
    void printAllProducts(const Inventory& inv);                    // current list order
    void printInventoryReport(const Inventory& inv);                // stock + value + summary
    void printLowStockReport(const Inventory& inv);                 // quantity <= reorder level
    void printTransactions(const Inventory& inv, int productId);    // productId 0 = all
}

#endif
