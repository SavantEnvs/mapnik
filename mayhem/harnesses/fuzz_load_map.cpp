// Map XML stylesheet: load_map_string() (XML, symbolizers, expressions, transforms, colors,
// inline csv/geojson datasources) then a 64x64 render with the AGG renderer.
#include "common.hpp"
#include <mapnik/map.hpp>
#include <mapnik/load_map.hpp>
#include <mapnik/agg_renderer.hpp>
#include <mapnik/image.hpp>
#include <mapnik/font_engine_freetype.hpp>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    fuzz::init();
    // Fonts ship in the source tree. Registering them once is global state that inputs only read.
    char const* fonts = std::getenv("MAPNIK_FONT_DIR");
    mapnik::freetype_engine::register_fonts(fonts ? fonts : "/mayhem/fonts", true);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string in(reinterpret_cast<const char*>(data), size);
    try
    {
        mapnik::Map m(64, 64);
        mapnik::load_map_string(m, in, false);
        m.resize(64, 64);
        m.zoom_all();
        mapnik::image_rgba8 im(64, 64);
        mapnik::agg_renderer<mapnik::image_rgba8> r(m, im);
        r.apply();
    }
    catch (std::exception const&)
    {}
    return 0;
}
