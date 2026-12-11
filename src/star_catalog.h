#pragma once

#include <string>
#include <vector>

struct CatalogStar {
    std::string name;
    double raDeg = 0.0;
    double decDeg = 0.0;
    double mag = 0.0;
};

std::vector<CatalogStar> loadCatalog(const std::string& path);
