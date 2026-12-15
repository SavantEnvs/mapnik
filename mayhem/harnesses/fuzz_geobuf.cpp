// Geobuf datasource (plugins/input/geobuf: geobuf.hpp, a protozero decoder). mapnik only opens
// geobuf from disk, so the input is written to input.geobuf in the per-process scratch directory
// and read with datasource_cache::create({type=geobuf, file=...}) + features().
// The file is re-read on every create(); nothing about it is cached across inputs.
#include "common.hpp"
#include <cstdint>
#include <exception>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fuzz::init();
    std::string const path = fuzz::write_scratch("input.geobuf", reinterpret_cast<char const*>(data), size);
    try
    {
        mapnik::parameters params;
        params["type"] = std::string("geobuf");
        params["file"] = path;
        fuzz::read_all(params);
    }
    catch (std::exception const&)
    {}
    return 0;
}
