// Shapefile datasource (plugins/input/shape: shape_io, shape_featureset, dbf_file).
// mapnik only opens shapefiles from disk, as <base>.shp + <base>.shx + <base>.dbf, so the input
// is split into those three files: two little-endian uint32 lengths (shp, shx), then the .shp
// bytes, the .shx bytes, and the rest is the .dbf. They are written to the per-process scratch
// directory and read with datasource_cache::create({type=shape, file=<base>}) + features().
//
// State: shapefiles are memory-mapped through mapped_memory_cache, keyed by path, and the path is
// the same for every input, so the cache is cleared before and after each input.
#include "common.hpp"
#include <mapnik/mapped_memory_cache.hpp>
#include <cstdint>
#include <cstring>
#include <exception>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fuzz::init();
    if (size < 8)
        return -1; // no split header
    std::uint32_t shp_len, shx_len;
    std::memcpy(&shp_len, data, 4);
    std::memcpy(&shx_len, data + 4, 4);
    char const* p = reinterpret_cast<char const*>(data) + 8;
    std::size_t n = size - 8;
    if (shp_len > n || shx_len > n - shp_len)
        return -1; // lengths point past the input
    std::string const base = fuzz::scratch_dir() + "/input";
    fuzz::write_scratch("input.shp", p, shp_len);
    fuzz::write_scratch("input.shx", p + shp_len, shx_len);
    fuzz::write_scratch("input.dbf", p + shp_len + shx_len, n - shp_len - shx_len);
    mapnik::mapped_memory_cache::instance().clear();
    try
    {
        mapnik::parameters params;
        params["type"] = std::string("shape");
        params["file"] = base;
        fuzz::read_all(params);
    }
    catch (std::exception const&)
    {}
    mapnik::mapped_memory_cache::instance().clear();
    return 0;
}
