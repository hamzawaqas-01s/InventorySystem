// Inventory.cpp
#include "Inventory.h"
#include "InputUtils.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <vector>

const double Inventory::MAX_PRICE = 1000000.0;

static std::string num(long long v) { std::ostringstream o; o << v; return o.str(); }

Inventory::Inventory(const std::string& dataDir) {
    std::string d = dataDir;
    if (!d.empty() && d[d.size() - 1] != '/' && d[d.size() - 1] != '\\') d += '/';
    productFile_ = d + "products.txt";
    txnFile_     = d + "transactions.txt";
}

// ===================== VALIDATION =====================

bool Inventory::checkId(long long id, std::string& msg) {
    if (id < 1 || id > MAX_ID) {
        msg = "Invalid product ID. The ID must be a whole number between 1 and " + num(MAX_ID) + ".";
        return false;
    }
    return true;
}

bool Inventory::checkName(const std::string& name, std::string& msg) {
    std::string n = InputUtils::trim(name);
    if (n.empty()) { msg = "Invalid product name. The name cannot be empty."; return false; }
    if ((int)n.size() > MAX_NAME_LEN) {
        msg = "Invalid product name. The name cannot be longer than " + num(MAX_NAME_LEN) + " characters.";
        return false;
    }
    for (size_t i = 0; i < n.size(); ++i) {
        unsigned char c = (unsigned char)n[i];
        if (c == '|' || c < 32) {
            msg = "Invalid product name. The characters '|' and control characters are not allowed.";
            return false;
        }
    }
    return true;
}

bool Inventory::checkQuantity(long long qty, std::string& msg) {
    if (qty < 0 || qty > MAX_QUANTITY) {
        msg = "Invalid quantity. The quantity must be between 0 and " + num(MAX_QUANTITY) + ".";
        return false;
    }
    return true;
}

bool Inventory::checkPrice(double price, std::string& msg) {
    if (price < 0.0 || price > MAX_PRICE) {
        msg = "Invalid price. The price must be between 0.00 and 1000000.00.";
        return false;
    }
    return true;
}

bool Inventory::checkReorder(long long level, std::string& msg) {
    if (level < 0 || level > MAX_QUANTITY) {
        msg = "Invalid reorder level. It must be between 0 and " + num(MAX_QUANTITY) + ".";
        return false;
    }
    return true;
}

bool Inventory::checkNewId(long long id, std::string& msg) const {
    if (!checkId(id, msg)) return false;
    if (products_.findById((int)id)) {
        msg = "Duplicate product ID: a product with ID " + num(id) + " already exists.";
        return false;
    }
    return true;
}

const Product* Inventory::findProduct(long long id) const {
    if (id < 1 || id > MAX_ID) return 0;
    return products_.findById((int)id);
}

Product* Inventory::mutableProduct(long long id, std::string& msg) {
    if (id >= 1 && id <= MAX_ID) {
        Product* p = products_.findById((int)id);
        if (p) return p;
    }
    msg = "Product with ID " + num(id) + " was not found.";
    return 0;
}

void Inventory::persist(std::string& msg) const {
    if (!save()) msg += " WARNING: the data could not be written to the file.";
}

// ===================== PRODUCT MANAGEMENT =====================

bool Inventory::addProduct(long long id, const std::string& rawName, long long qty,
                           double price, long long reorder, std::string& msg) {
    if (!checkNewId(id, msg)) return false;
    std::string name = InputUtils::trim(rawName);
    if (!checkName(name, msg))     return false;
    if (!checkQuantity(qty, msg))  return false;
    if (!checkPrice(price, msg))   return false;
    if (!checkReorder(reorder, msg)) return false;

    Product p((int)id, name, (int)qty, price, (int)reorder);
    products_.insert(p);
    if (qty > 0) txns_.record(p.id, p.name, TXN_OPENING, p.quantity, p.quantity);
    msg = "Product added successfully (ID " + num(id) + ", " + name + ").";
    persist(msg);
    return true;
}

bool Inventory::updateName(long long id, const std::string& rawName, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    std::string name = InputUtils::trim(rawName);
    if (!checkName(name, msg)) return false;
    std::string old = p->name;
    p->name = name;
    msg = "Product " + num(id) + " renamed from '" + old + "' to '" + name + "'.";
    persist(msg);
    return true;
}

bool Inventory::updatePrice(long long id, double price, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    if (!checkPrice(price, msg)) return false;
    p->price = price;
    msg = "Price of product " + num(id) + " updated successfully.";
    persist(msg);
    return true;
}

bool Inventory::updateReorderLevel(long long id, long long level, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    if (!checkReorder(level, msg)) return false;
    p->reorderLevel = (int)level;
    msg = "Reorder level of product " + num(id) + " updated to " + num(level) + ".";
    persist(msg);
    return true;
}

bool Inventory::updateQuantity(long long id, long long newQty, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    if (!checkQuantity(newQty, msg)) return false;
    int delta = (int)newQty - p->quantity;
    if (delta == 0) { msg = "Quantity is already " + num(newQty) + ". No change made."; return true; }
    p->quantity = (int)newQty;
    txns_.record(p->id, p->name, TXN_ADJUST, delta, p->quantity);   // keep the audit trail complete
    msg = "Quantity of product " + num(id) + " adjusted to " + num(newQty) + " (recorded as ADJUST).";
    persist(msg);
    return true;
}

bool Inventory::deleteProduct(long long id, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    std::string name = p->name;
    products_.remove((int)id);
    msg = "Product " + num(id) + " (" + name + ") deleted successfully.";
    persist(msg);
    return true;
}

void Inventory::sortProducts(SortField field, bool ascending) {
    products_.sort(field, ascending);
    std::string ignore;
    persist(ignore);
}

// ===================== STOCK TRANSACTIONS =====================

bool Inventory::stockIn(long long id, long long qty, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    if (qty < 1) { msg = "Invalid quantity. Stock-in quantity must be a positive whole number."; return false; }
    if ((long long)p->quantity + qty > MAX_QUANTITY) {
        msg = "Stock-in rejected: the resulting quantity would exceed the maximum of " +
              num(MAX_QUANTITY) + " (current: " + num(p->quantity) + ").";
        return false;
    }
    p->quantity += (int)qty;
    txns_.record(p->id, p->name, TXN_IN, (int)qty, p->quantity);
    msg = "Stock-in successful: +" + num(qty) + " unit(s) of '" + p->name +
          "'. New quantity: " + num(p->quantity) + ".";
    persist(msg);
    return true;
}

bool Inventory::stockOut(long long id, long long qty, std::string& msg) {
    Product* p = mutableProduct(id, msg);
    if (!p) return false;
    if (qty < 1) { msg = "Invalid quantity. Stock-out quantity must be a positive whole number."; return false; }
    if (p->quantity == 0) {
        msg = "Stock-out rejected: '" + p->name + "' (ID " + num(id) + ") has zero stock.";
        return false;
    }
    if (qty > p->quantity) {
        msg = "Stock-out rejected: insufficient stock. Requested: " + num(qty) +
              ", Available: " + num(p->quantity) + ".";
        return false;
    }
    p->quantity -= (int)qty;
    txns_.record(p->id, p->name, TXN_OUT, -(int)qty, p->quantity);
    msg = "Stock-out successful: -" + num(qty) + " unit(s) of '" + p->name +
          "'. New quantity: " + num(p->quantity) + ".";
    if (p->isLowStock())
        msg += " WARNING: stock is at or below the reorder level (" + num(p->reorderLevel) + ").";
    persist(msg);
    return true;
}

// ===================== FILE HANDLING =====================
// products.txt     : id|name|quantity|price|reorderLevel
// transactions.txt : txnId|productId|productName|type|change|balanceAfter|timestamp

static std::vector<std::string> splitFields(const std::string& line, char sep) {
    std::vector<std::string> f;
    std::string cur;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == sep) { f.push_back(cur); cur.clear(); }
        else cur += line[i];
    }
    f.push_back(cur);
    return f;
}

LoadSummary Inventory::load() {
    LoadSummary s;
    products_.clear();
    txns_.clear();
    std::string line, msg;

    std::ifstream pf(productFile_.c_str());
    if (pf) {
        s.anyFileFound = true;
        while (std::getline(pf, line)) {
            if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
            if (InputUtils::trim(line).empty()) continue;
            std::vector<std::string> f = splitFields(line, '|');
            long long id, qty, reorder; double price;
            bool ok = f.size() == 5 &&
                      InputUtils::parseInteger(f[0], id)  && checkId(id, msg) &&
                      checkName(f[1], msg) &&
                      InputUtils::parseInteger(f[2], qty) && checkQuantity(qty, msg) &&
                      InputUtils::parseDouble (f[3], price) && checkPrice(price, msg) &&
                      InputUtils::parseInteger(f[4], reorder) && checkReorder(reorder, msg);
            if (ok) ok = products_.insert(Product((int)id, InputUtils::trim(f[1]),
                                                  (int)qty, price, (int)reorder));  // false => duplicate
            if (ok) ++s.products; else ++s.skippedLines;
        }
    }

    std::ifstream tf(txnFile_.c_str());
    if (tf) {
        s.anyFileFound = true;
        while (std::getline(tf, line)) {
            if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
            if (InputUtils::trim(line).empty()) continue;
            std::vector<std::string> f = splitFields(line, '|');
            long long tid, pid, change, bal, ts; TxnType type;
            bool ok = f.size() == 7 &&
                      InputUtils::parseInteger(f[0], tid) && tid > 0 &&
                      InputUtils::parseInteger(f[1], pid) && pid > 0 &&
                      txnTypeFromString(f[3], type) &&
                      InputUtils::parseInteger(f[4], change) &&
                      InputUtils::parseInteger(f[5], bal) && bal >= 0 &&
                      InputUtils::parseInteger(f[6], ts);
            if (ok) {
                Transaction t;
                t.txnId = (int)tid; t.productId = (int)pid; t.productName = f[2];
                t.type = type; t.change = (int)change; t.balanceAfter = (int)bal;
                t.timestamp = (time_t)ts;
                txns_.append(t);
                ++s.transactions;
            } else ++s.skippedLines;
        }
    }
    return s;
}

bool Inventory::save() const {
    std::ofstream pf(productFile_.c_str());
    if (!pf) return false;
    for (const ProductNode* n = products_.head(); n; n = n->next)
        pf << n->data.id << '|' << n->data.name << '|' << n->data.quantity << '|'
           << std::fixed << std::setprecision(2) << n->data.price << '|'
           << n->data.reorderLevel << '\n';
    pf.close();
    if (!pf) return false;

    std::ofstream tf(txnFile_.c_str());
    if (!tf) return false;
    for (const TxnNode* n = txns_.head(); n; n = n->next)
        tf << n->data.txnId << '|' << n->data.productId << '|' << n->data.productName << '|'
           << txnTypeToString(n->data.type) << '|' << n->data.change << '|'
           << n->data.balanceAfter << '|' << (long long)n->data.timestamp << '\n';
    tf.close();
    return !tf.fail();
}
