# Inventory and Stock Management System (C++)

Open-Ended Lab (OEL) - integrated console application that manages product records, stock
levels and stock transactions using linked lists, searching/sorting algorithms and file storage.

## Features
| Module | Functionality |
|---|---|
| Product management | Add, update (name / price / reorder level / quantity), delete, search, display |
| Searching | Linear search by ID, binary search by ID, partial case-insensitive search by name |
| Sorting | Merge sort (on the linked list) by ID, name or quantity - ascending / descending |
| Stock transactions | Stock-in, stock-out (rejects zero / insufficient stock), full transaction log |
| Reports | Inventory report (stock, value, totals), low-stock report, transaction history |
| File handling | Auto-saves to `products.txt` and `transactions.txt`; reloaded on start-up |
| Validation | IDs, names, quantities, prices, reorder levels; duplicate IDs; corrupted file lines |

## Project structure
```
main.cpp            menu and user interaction
MenuGUI.h/.cpp      graphical interface: sidebar menu, forms and tables (Win32, no extra libraries)
Inventory.h/.cpp    business rules, validation, stock transactions, file load/save
ProductList.h/.cpp  singly linked list + linear/binary search + merge sort
TransactionLog.h/.cpp  linked list of stock transactions
Reports.h/.cpp      tables and reports
InputUtils.h/.cpp   safe input parsing / string helpers
Product.h           Product record and list node
```

## Build and run
**Command line (g++ / MinGW):**
```
make
./inventory            # data files are created in the current folder
```
or `g++ -std=c++11 -o inventory *.cpp`

**Code::Blocks:** File > New > Project > Console application (C++), delete the template
`main.cpp`, add all `.cpp` / `.h` files, then Build and Run. (Project > Build options: use `-std=c++11`.)

**Visual Studio:** Create an empty C++ Console project, add all files (Add > Existing Item), Build > Run.

Optional arguments: `inventory <data_folder> [--echo] [--console]` (`--echo` repeats typed input - used by the test runner and
selects the text menu; `--console` forces the old text menu instead of the graphical one).

## Data files
`products.txt`: `id|name|quantity|price|reorderLevel`
`transactions.txt`: `txnId|productId|productName|type|change|balanceAfter|timestamp`
