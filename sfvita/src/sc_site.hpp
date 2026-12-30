#pragma once
#include <string>

namespace SC {
using std::string;
constexpr const char *scAddresses[] = {"https://streamingunity.day/", "https://streamingcommunityz.place/"};
constexpr size_t maxUrlSize = 280;
constexpr size_t maxScHost = 253;

// Only HTTPS origins are eligible. No query strings, user credentials or arbitrary paths.
bool validScHost(const string &host) {
    if (host.empty() || host.size() > maxScHost || host.find('.') == string::npos)
        return false;
    size_t start = 0;
    for (size_t i = 0; i <= host.size(); ++i) {
        if (i == host.size() || host[i] == '.') {
            if (i == start || i - start > 63 || host[start] == '-' || host[i - 1] == '-')
                return false;
            if (i == host.size()) {
                if (i - start < 2)
                    return false;
                for (size_t j = start; j < i; ++j)
                    if (host[j] < 'a' || host[j] > 'z')
                        return false;
            }
            start = i + 1;
        } else if (!(host[i] >= 'a' && host[i] <= 'z') && !(host[i] >= '0' && host[i] <= '9') &&
                   host[i] != '-')
            return false;
    }
    return true;
}
string canonicalScUrl(string input, const string &lang = "it") {
    if (input.size() > maxUrlSize)
        return {};
    for (char &c : input)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    if (input.rfind("https://", 0) != 0)
        return {};
    auto slash = input.find('/', 8);
    string hostname = input.substr(8, slash - 8);
    if (!validScHost(hostname))
        return {};
    if (slash != string::npos) {
        auto path = input.substr(slash);
        if (path != "/" && path != "/" + lang && path != "/" + lang + "/")
            return {};
    }
    return "https://" + hostname + "/";
}
string scSite(const string &lang, const string &scUrl = {}) {
    auto url = canonicalScUrl(scUrl, lang);
    return (url.empty() ? string(scAddresses[0]) : url) + lang;
}
} // namespace SC
