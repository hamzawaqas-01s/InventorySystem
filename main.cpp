#include <iostream>
#include <sstream>
#include "Inventory.h"
#include "Reports.h"
#include "InputUtils.h"
#include "MenuGUI.h"

using namespace std;
using namespace InputUtils;

static void ok (const string& m) { cout << "  [OK] "    << m << endl; }
static void err(const string& m) { cout << "  [Error] " << m << endl; }

static void printMenu() {
    cout << "\n==================== INVENTORY & STOCK MANAGEMENT SYSTEM ====================\n"
         << "  PRODUCT MANAGEMENT            STOCK TRANSACTIONS      REPORTS\n"
         << "  1. Add product                6. Stock-in             8. Inventory report\n"
         << "  2. Update product             7. Stock-out            9. Low-stock report\n"
         << "  3. Delete product                                    10. Transaction history\n"
         << "  4. Search product\n"
         << "  5. Display / sort products                            0. Save and Exit\n"
         << "-----------------------------------------------------------------------------\n";
}

// ---------- 1. Add ----------
static void handleAdd(Inventory& inv) {
    long long id, qty, reorder; double price; string name, msg;
    if (!askInteger("  Enter product ID (1-999999)       : ", id)) return;
    if (!inv.checkNewId(id, msg)) { err(msg); return; }
    if (!askString("  Enter product name (max 30 chars) : ", name)) return;
    if (!Inventory::checkName(name, msg)) { err(msg); return; }
    if (!askInteger("  Enter initial quantity            : ", qty)) return;
    if (!Inventory::checkQuantity(qty, msg)) { err(msg); return; }
    if (!askDouble ("  Enter unit price                  : ", price)) return;
    if (!Inventory::checkPrice(price, msg)) { err(msg); return; }
    if (!askInteger("  Enter reorder level               : ", reorder)) return;
    if (!Inventory::checkReorder(reorder, msg)) { err(msg); return; }
    if (inv.addProduct(id, name, qty, price, reorder, msg)) ok(msg); else err(msg);
}

// ---------- 2. Update ----------
static void handleUpdate(Inventory& inv) {
    if (inv.products().empty()) { err("The inventory is empty. Nothing to update."); return; }
    long long id, choice; string msg;
    if (!askInteger("  Enter ID of the product to update : ", id)) return;
    const Product* p = inv.findProduct(id);
    if (!p) { ostringstream o; o << "Product with ID " << id << " was not found."; err(o.str()); return; }
    Reports::printProducts(vector<const Product*>(1, p));
    cout << "  What do you want to update?\n"
         << "    1. Name   2. Price   3. Reorder level   4. Quantity (stock correction)\n";
    if (!askInteger("  Enter choice                      : ", choice)) return;
    bool done = false;
    if (choice == 1) {
        string name;
        if (!askString("  Enter new name                    : ", name)) return;
        done = inv.updateName(id, name, msg);
    } else if (choice == 2) {
        double price;
        if (!askDouble("  Enter new price                   : ", price)) return;
        done = inv.updatePrice(id, price, msg);
    } else if (choice == 3) {
        long long level;
        if (!askInteger("  Enter new reorder level           : ", level)) return;
        done = inv.updateReorderLevel(id, level, msg);
    } else if (choice == 4) {
        long long q;
        if (!askInteger("  Enter corrected quantity          : ", q)) return;
        done = inv.updateQuantity(id, q, msg);
    } else { err("Invalid choice. Please select 1-4."); return; }
    if (done) ok(msg); else err(msg);
}

// ---------- 3. Delete ----------
static void handleDelete(Inventory& inv) {
    if (inv.products().empty()) { err("The inventory is empty. Nothing to delete."); return; }
    long long id; string msg; bool yes;
    if (!askInteger("  Enter ID of the product to delete : ", id)) return;
    const Product* p = inv.findProduct(id);
    if (!p) { inv.deleteProduct(id, msg); err(msg); return; }
    Reports::printProducts(vector<const Product*>(1, p));
    if (!askYesNo("  Are you sure you want to delete it? (y/n): ", yes)) return;
    if (!yes) { cout << "  Deletion cancelled.\n"; return; }
    if (inv.deleteProduct(id, msg)) ok(msg); else err(msg);
}

// ---------- 4. Search ----------
static void handleSearch(Inventory& inv) {
    if (inv.products().empty()) { err("The inventory is empty. Nothing to search."); return; }
    cout << "  Search options:\n"
         << "    1. By ID - Linear Search\n"
         << "    2. By ID - Binary Search\n"
         << "    3. By Name (partial, case-insensitive)\n";
    long long choice;
    if (!askInteger("  Enter choice                      : ", choice)) return;
    if (choice == 1 || choice == 2) {
        long long id; int steps = 0;
        if (!askInteger("  Enter product ID to search        : ", id)) return;
        const Product* p = 0;
        if (id >= 1 && id <= Inventory::MAX_ID)
            p = (choice == 1) ? inv.products().linearSearchById((int)id, steps)
                              : inv.products().binarySearchById((int)id, steps);
        const char* algo = (choice == 1) ? "Linear" : "Binary";
        if (p) {
            Reports::printProducts(vector<const Product*>(1, p));
            cout << "  " << algo << " search: product found after " << steps << " comparison(s).\n";
        } else {
            ostringstream o; o << "Product with ID " << id << " was not found (" << algo
                               << " search, " << steps << " comparison(s)).";
            err(o.str());
        }
    } else if (choice == 3) {
        string key;
        if (!askString("  Enter name or part of name        : ", key)) return;
        vector<const Product*> found = inv.products().searchByName(key);
        if (found.empty()) err("No product name matches '" + trim(key) + "'.");
        else Reports::printProducts(found);
    } else err("Invalid choice. Please select 1-3.");
}

// ---------- 5. Display / sort ----------
static void handleDisplay(Inventory& inv) {
    if (inv.products().empty()) { err("The inventory is empty. No products to display or sort."); return; }
    cout << "  Display options:\n"
         << "    1. Display all (current order)\n"
         << "    2. Sort by Product ID\n"
         << "    3. Sort by Name\n"
         << "    4. Sort by Quantity\n";
    long long choice, order;
    if (!askInteger("  Enter choice                      : ", choice)) return;
    if (choice == 1) { Reports::printAllProducts(inv); return; }
    if (choice < 2 || choice > 4) { err("Invalid choice. Please select 1-4."); return; }
    if (!askInteger("  Order (1 = Ascending, 2 = Descending): ", order)) return;
    if (order != 1 && order != 2) { err("Invalid order. Please select 1 or 2."); return; }
    inv.sortProducts((SortField)(choice - 1), order == 1);
    Reports::printAllProducts(inv);
}

// ---------- 6 / 7. Stock-in / Stock-out ----------
static void handleStock(Inventory& inv, bool stockIn) {
    if (inv.products().empty()) { err("The inventory is empty. Add a product first."); return; }
    long long id, qty; string msg;
    if (!askInteger("  Enter product ID                  : ", id)) return;
    const Product* p = inv.findProduct(id);
    if (!p) { ostringstream o; o << "Product with ID " << id << " was not found."; err(o.str()); return; }
    cout << "  Product: " << p->name << " | Current quantity: " << p->quantity << "\n";
    if (!askInteger(stockIn ? "  Enter quantity to add             : "
                            : "  Enter quantity to remove          : ", qty)) return;
    bool done = stockIn ? inv.stockIn(id, qty, msg) : inv.stockOut(id, qty, msg);
    if (done) ok(msg); else err(msg);
}

// ---------- 10. Transaction history ----------
static void handleHistory(Inventory& inv) {
    cout << "  History options:  1. All transactions   2. One product\n";
    long long choice;
    if (!askInteger("  Enter choice                      : ", choice)) return;
    if (choice == 1) Reports::printTransactions(inv, 0);
    else if (choice == 2) {
        long long id;
        if (!askInteger("  Enter product ID                  : ", id)) return;
        if (id < 1 || id > Inventory::MAX_ID) { err("Invalid product ID."); return; }
        Reports::printTransactions(inv, (int)id);
    } else err("Invalid choice. Please select 1 or 2.");
}

int main(int argc, char* argv[]) {
    string dir; bool echo = false, textMenu = false;
    for (int i = 1; i < argc; ++i) {
        string a = argv[i];
        if (a == "--echo") echo = true;
        else if (a == "--console") textMenu = true;      // force the old text menu
        else dir = a;
    }
    setEcho(echo);

    Inventory inv(dir);
    LoadSummary s = inv.load();
    cout << "Inventory and Stock Management System\n";
    if (!s.anyFileFound)
        cout << "No saved data found. Starting with an empty inventory.\n";
    else
        cout << "Data loaded from file: " << s.products << " product(s), "
             << s.transactions << " transaction(s).\n";
    if (s.skippedLines > 0)
        cout << "Warning: " << s.skippedLines << " invalid or duplicate line(s) in the data files were skipped.\n";

    // Graphical interface on Windows; the text menu is kept for --echo (test runner) / --console.
    bool useGui = MenuGUI::available() && !echo && !textMenu;
    if (useGui) {
        string welcome = !s.anyFileFound
            ? "No saved data found. Starting with an empty inventory."
            : "Data loaded from file: " + to_string(s.products) + " product(s), "
              + to_string(s.transactions) + " transaction(s).";
        if (s.skippedLines > 0)
            welcome += "  Warning: " + to_string(s.skippedLines) + " invalid or duplicate line(s) were skipped.";
        MenuGUI::run(inv, welcome);
    }

    while (!useGui) {
        printMenu();
        string line;
        if (!readLine("Enter your choice: ", line)) break;
        long long choice;
        if (!parseInteger(line, choice) || choice < 0 || choice > 10) {
            err("Invalid choice. Please enter a number between 0 and 10.");
            continue;
        }
        if (choice == 0) break;
        switch (choice) {
            case 1:  handleAdd(inv);                    break;
            case 2:  handleUpdate(inv);                 break;
            case 3:  handleDelete(inv);                 break;
            case 4:  handleSearch(inv);                 break;
            case 5:  handleDisplay(inv);                break;
            case 6:  handleStock(inv, true);            break;
            case 7:  handleStock(inv, false);           break;
            case 8:  Reports::printInventoryReport(inv); break;
            case 9:  Reports::printLowStockReport(inv);  break;
            case 10: handleHistory(inv);                break;
        }
        if (isEof()) break;
    }

    cout << (inv.save() ? "Data saved. Goodbye!\n" : "WARNING: data could not be saved!\n");
    return 0;
}