// Inline datasource harness body: datasource_cache::create({type=FUZZ_DS_TYPE, inline=<input>})
// then read every feature with every attribute. Included by fuzz_csv/fuzz_geojson/fuzz_topojson.
#include "common.hpp"
#include <cstdint>
#include <exception>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fuzz::init();
    try
    {
        mapnik::parameters p;
        p["type"] = std::string(FUZZ_DS_TYPE);
        p["inline"] = std::string(reinterpret_cast<const char*>(data), size);
        fuzz::read_all(p);
    }
    catch (std::exception const&)
    {}
    return 0;
}
