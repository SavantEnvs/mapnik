// WKT geometry parser (libmapnikwkt) and GeoJSON geometry parser (libmapnikjson),
// each round-tripped through the WKT / GeoJSON generators.
#include <mapnik/wkt/wkt_factory.hpp>
#include <mapnik/util/geometry_to_wkt.hpp>
#include <mapnik/util/geometry_to_geojson.hpp>
#include <mapnik/json/geometry_parser.hpp>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string in(reinterpret_cast<const char*>(data), size);
    try
    {
        mapnik::geometry::geometry<double> g;
        if (mapnik::from_wkt(in, g))
        {
            std::string out;
            mapnik::util::to_wkt(out, g);
            std::string js;
            mapnik::util::to_geojson(js, g);
        }
        mapnik::geometry::geometry<double> g2;
        if (mapnik::json::from_geojson(in, g2))
        {
            std::string out;
            mapnik::util::to_wkt(out, g2);
        }
    }
    catch (std::exception const&)
    {}
    return 0;
}
