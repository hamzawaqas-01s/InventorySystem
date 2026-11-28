// MenuGUI.h - Graphical main menu (Win32). Only the menu is graphical; every
//             operation still runs in the console exactly as before.
#ifndef MENUGUI_H
#define MENUGUI_H

namespace MenuGUI {
    // True when a graphical menu can be shown (Windows builds only).
    bool available();

    // Shows the main menu window and waits for the user to click an option.
    // Returns the same number the old text menu used:
    //   1-5 product management, 6-7 stock-in / stock-out, 8-10 reports,
    //   0 = Save and Exit (also returned when the window is closed with the X button).
    int showMainMenu();
}

#endif
