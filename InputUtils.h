// InputUtils.h - Safe console input and string helpers
#ifndef INPUTUTILS_H
#define INPUTUTILS_H

#include <string>

namespace InputUtils {
    void        setEcho(bool on);   // echo typed lines (used when input is piped from a script)
    bool        isEof();            // true once standard input has ended

    std::string trim(const std::string& s);
    std::string toLower(const std::string& s);

    bool parseInteger(const std::string& s, long long& out);  // whole numbers only
    bool parseDouble (const std::string& s, double& out);     // plain decimals only (no exponent)

    // Prompt + read one line. Returns false on end of input.
    bool readLine(const std::string& prompt, std::string& out);
    // Prompt + parse. On bad input an error is printed and false is returned.
    bool askInteger(const std::string& prompt, long long& out);
    bool askDouble (const std::string& prompt, double& out);
    bool askString (const std::string& prompt, std::string& out);
    bool askYesNo  (const std::string& prompt, bool& yes);
}

#endif
