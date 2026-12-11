#include "star_catalog.h"

#include <fstream>

#include <cstdlib>

namespace {

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> out;
    size_t start = 0;
    while (true) {
        const size_t comma = line.find(',', start);
        if (comma == std::string::npos) {
            out.push_back(line.substr(start));
            break;
        }
        out.push_back(line.substr(start, comma - start));
        start = comma + 1;
    }
    return out;
}

}

std::vector<CatalogStar> loadCatalog(const std::string& path) {
    std::vector<CatalogStar> stars;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::vector<std::string> fields = splitCsv(line);
        if (fields.size() < 4) continue;
        CatalogStar s;
        s.name = fields[0];
        s.raDeg = std::atof(fields[1].c_str());
        s.decDeg = std::atof(fields[2].c_str());
        s.mag = std::atof(fields[3].c_str());
        if (s.raDeg != 0.0 || s.decDeg != 0.0) stars.push_back(s);
    }
    return stars;
}
