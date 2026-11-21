// InputUtils.cpp
#include "InputUtils.h"
#include <iostream>
#include <cstdlib>
#include <cerrno>
#include <cctype>
#include <cmath>

namespace InputUtils {

static bool g_eof  = false;
static bool g_echo = false;

void setEcho(bool on) { g_echo = on; }
bool isEof()          { return g_eof; }

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b])) ++b;
    while (e > b && std::isspace((unsigned char)s[e - 1])) --e;
    return s.substr(b, e - b);
}

std::string toLower(const std::string& s) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); ++i) r[i] = (char)std::tolower((unsigned char)r[i]);
    return r;
}

bool parseInteger(const std::string& in, long long& out) {
    std::string s = trim(in);
    if (s.empty()) return false;
    size_t i = (s[0] == '+' || s[0] == '-') ? 1 : 0;
    if (i >= s.size()) return false;
    for (size_t k = i; k < s.size(); ++k)
        if (!std::isdigit((unsigned char)s[k])) return false;
    errno = 0;
    long long v = std::strtoll(s.c_str(), 0, 10);
    if (errno == ERANGE) return false;
    out = v;
    return true;
}

bool parseDouble(const std::string& in, double& out) {
    std::string s = trim(in);
    if (s.empty()) return false;
    int dots = 0, digits = 0;
    for (size_t k = 0; k < s.size(); ++k) {
        char c = s[k];
        if (std::isdigit((unsigned char)c)) ++digits;
        else if (c == '.') ++dots;
        else if ((c == '+' || c == '-') && k == 0) { /* leading sign ok */ }
        else return false;
    }
    if (digits == 0 || dots > 1) return false;
    errno = 0;
    double v = std::strtod(s.c_str(), 0);
    if (errno == ERANGE || !std::isfinite(v)) return false;
    out = v;
    return true;
}

bool readLine(const std::string& prompt, std::string& out) {
    std::cout << prompt << std::flush;
    if (!std::getline(std::cin, out)) {
        g_eof = true;
        out.clear();
        std::cout << std::endl;
        return false;
    }
    if (!out.empty() && out[out.size() - 1] == '\r') out.erase(out.size() - 1);
    if (g_echo) std::cout << out << std::endl;
    return true;
}

bool askInteger(const std::string& prompt, long long& out) {
    std::string line;
    if (!readLine(prompt, line)) return false;
    if (!parseInteger(line, out)) {
        std::cout << "  [Error] Invalid input: please enter a whole number." << std::endl;
        return false;
    }
    return true;
}

bool askDouble(const std::string& prompt, double& out) {
    std::string line;
    if (!readLine(prompt, line)) return false;
    if (!parseDouble(line, out)) {
        std::cout << "  [Error] Invalid input: please enter a valid number (e.g. 25.50)." << std::endl;
        return false;
    }
    return true;
}

bool askString(const std::string& prompt, std::string& out) {
    return readLine(prompt, out);
}

bool askYesNo(const std::string& prompt, bool& yes) {
    std::string line;
    if (!readLine(prompt, line)) return false;
    line = toLower(trim(line));
    yes = (line == "y" || line == "yes");
    return true;
}

} // namespace InputUtils
