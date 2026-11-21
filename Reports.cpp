// Reports.cpp
#include "Reports.h"
#include <iostream>
#include <iomanip>
#include <ctime>

namespace Reports {

static const char* statusOf(const Product& p) {
    if (p.isOutOfStock()) return "OUT OF STOCK";
    if (p.isLowStock())   return "LOW STOCK";
    return "In stock";
}

static void line(int n, char c = '-') { std::cout << std::string(n, c) << "\n"; }

void printProducts(const std::vector<const Product*>& items) {
    std::cout << std::fixed << std::setprecision(2);
    line(88);
    std::cout << std::left << std::setw(8) << "ID" << std::setw(32) << "Name"
              << std::right << std::setw(9) << "Qty" << std::setw(12) << "Price"
              << std::setw(9) << "Reorder" << "  " << std::left << "Status" << "\n";
    line(88);
    for (size_t i = 0; i < items.size(); ++i) {
        const Product& p = *items[i];
        std::cout << std::left << std::setw(8) << p.id << std::setw(32) << p.name
                  << std::right << std::setw(9) << p.quantity << std::setw(12) << p.price
                  << std::setw(9) << p.reorderLevel << "  " << std::left << statusOf(p) << "\n";
    }
    line(88);
    std::cout << items.size() << " product(s) listed.\n";
}

void printAllProducts(const Inventory& inv) {
    if (inv.products().empty()) { std::cout << "  The inventory is empty. No products to display.\n"; return; }
    printProducts(inv.products().toVector());
}

void printInventoryReport(const Inventory& inv) {
    if (inv.products().empty()) { std::cout << "  The inventory is empty. No report to generate.\n"; return; }
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\n                         INVENTORY STOCK REPORT\n";
    line(92, '=');
    std::cout << std::left << std::setw(8) << "ID" << std::setw(30) << "Name"
              << std::right << std::setw(9) << "Qty" << std::setw(12) << "Unit Price"
              << std::setw(15) << "Stock Value" << "  " << std::left << "Status" << "\n";
    line(92);
    int lowCount = 0, outCount = 0;
    long long units = 0;
    double totalValue = 0.0;
    for (const ProductNode* n = inv.products().head(); n; n = n->next) {
        const Product& p = n->data;
        double value = p.quantity * p.price;
        std::cout << std::left << std::setw(8) << p.id << std::setw(30) << p.name
                  << std::right << std::setw(9) << p.quantity << std::setw(12) << p.price
                  << std::setw(15) << value << "  " << std::left << statusOf(p) << "\n";
        units += p.quantity; totalValue += value;
        if (p.isOutOfStock()) ++outCount;
        if (p.isLowStock())   ++lowCount;      // includes out-of-stock items
    }
    line(92);
    std::cout << "Total products        : " << inv.products().size() << "\n"
              << "Total units in stock  : " << units << "\n"
              << "Total inventory value : " << totalValue << "\n"
              << "Low-stock products    : " << lowCount << " (of which out of stock: " << outCount << ")\n";
    line(92, '=');
}

void printLowStockReport(const Inventory& inv) {
    std::vector<const Product*> low;
    for (const ProductNode* n = inv.products().head(); n; n = n->next)
        if (n->data.isLowStock()) low.push_back(&n->data);
    std::cout << "\n  LOW-STOCK REPORT (quantity <= reorder level)\n";
    if (low.empty()) { std::cout << "  No low-stock products found. All items are sufficiently stocked.\n"; return; }
    printProducts(low);
}

void printTransactions(const Inventory& inv, int productId) {
    int shown = 0;
    std::cout << "\n  TRANSACTION HISTORY";
    if (productId > 0) std::cout << " (product ID " << productId << ")";
    std::cout << "\n";
    line(96);
    std::cout << std::left << std::setw(7) << "TxnID" << std::setw(21) << "Date/Time"
              << std::setw(8) << "Prod" << std::setw(24) << "Product Name" << std::setw(12) << "Type"
              << std::right << std::setw(9) << "Change" << std::setw(10) << "Balance" << "\n";
    line(96);
    for (const TxnNode* n = inv.transactions().head(); n; n = n->next) {
        const Transaction& t = n->data;
        if (productId > 0 && t.productId != productId) continue;
        char buf[32];
        time_t ts = t.timestamp;
        struct tm tmv;
#if defined(_MSC_VER)
        localtime_s(&tmv, &ts);              // Visual Studio (safe version)
#else
        tmv = *std::localtime(&ts);          // Code::Blocks / MinGW / GCC
#endif
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
        std::cout << std::left << std::setw(7) << t.txnId << std::setw(21) << buf
                  << std::setw(8) << t.productId << std::setw(24) << t.productName.substr(0, 23)
                  << std::setw(12) << txnTypeToString(t.type) << std::right
                  << std::setw(9) << std::showpos << t.change << std::noshowpos
                  << std::setw(10) << t.balanceAfter << "\n";
        ++shown;
    }
    line(96);
    if (shown == 0) std::cout << "  No transactions recorded.\n";
    else            std::cout << shown << " transaction(s) listed.\n";
}

} // namespace Reports
