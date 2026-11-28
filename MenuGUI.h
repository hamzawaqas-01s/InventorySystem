// MenuGUI.h - Complete graphical interface (Win32): main menu, forms and tables.
//             The inventory logic is NOT duplicated: every button calls the same
//             Inventory / ProductList / Reports code that the console menu uses.
#ifndef MENUGUI_H
#define MENUGUI_H

#include <string>

class Inventory;

namespace MenuGUI {
    // True when the graphical interface can be used (Windows builds only).
    bool available();

    // Runs the whole application window. Returns when the user clicks "Save and Exit"
    // (or closes the window). 'welcome' is shown in the status line at start-up.
    // Data is saved by the caller afterwards (inv.save()), exactly like the text menu.
    void run(Inventory& inv, const std::string& welcome);
}

#endif