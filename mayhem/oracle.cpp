// Known-answer checks over mapnik's public parsers, run by mayhem/test.sh.
// Prints one "PASS <name>" / "FAIL <name>: <detail>" line per check.
#include <mapnik/mapnik.hpp>
#include <mapnik/datasource.hpp>
#include <mapnik/datasource_cache.hpp>
#include <mapnik/featureset.hpp>
#include <mapnik/feature.hpp>
#include <mapnik/query.hpp>
#include <mapnik/params.hpp>
#include <mapnik/wkt/wkt_factory.hpp>
#include <mapnik/wkb.hpp>
#include <mapnik/util/geometry_to_wkt.hpp>
#include <mapnik/expression.hpp>
#include <mapnik/expression_evaluator.hpp>
#include <mapnik/expression_string.hpp>
#include <mapnik/feature_factory.hpp>
#include <mapnik/value.hpp>
#include <mapnik/attribute.hpp>
#include <mapnik/map.hpp>
#include <mapnik/load_map.hpp>
#include <mapnik/layer.hpp>
#include <mapnik/image_reader.hpp>
#include <mapnik/image_any.hpp>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <functional>

static int failures = 0;

static void check(std::string const& name, std::function<std::string()> fn)
{
    std::string err;
    try
    {
        err = fn();
    }
    catch (std::exception const& e)
    {
        err = std::string("exception: ") + e.what();
    }
    if (err.empty())
        std::cout << "PASS " << name << std::endl;
    else
    {
        std::cout << "FAIL " << name << ": " << err << std::endl;
        ++failures;
    }
}

static std::vector<std::string> read_ds(std::string const& type, std::string const& inline_data, std::string attr)
{
    mapnik::parameters p;
    p["type"] = type;
    p["inline"] = inline_data;
    auto ds = mapnik::datasource_cache::instance().create(p);
    mapnik::query q(ds->envelope());
    auto const desc = ds->get_descriptor(); // returned by value: keep it alive
    for (auto const& a : desc.get_descriptors())
        q.add_property_name(a.get_name());
    std::vector<std::string> out;
    auto fs = ds->features(q);
    while (auto f = fs->next())
    {
        std::string wkt;
        mapnik::util::to_wkt(wkt, f->get_geometry());
        out.push_back(wkt + "|" + f->get(attr).to_string());
    }
    return out;
}

static std::string join(std::vector<std::string> const& v)
{
    std::string s;
    for (auto const& x : v)
        s += x + ";";
    return s;
}

int main()
{
    mapnik::setup();

    check("csv_inline_points", [] {
        auto r = read_ds("csv", "x,y,name\n1,2,foo\n3.5,-4,bar\n", "name");
        std::string s = join(r);
        return s == "POINT(1 2)|foo;POINT(3.5 -4)|bar;" ? "" : "got " + s;
    });
    check("csv_wkt_column_and_bool", [] {
        auto r = read_ds("csv", "wkt|flag\n\"LINESTRING(0 0,1 1)\"|TRUE\n", "flag");
        std::string s = join(r);
        return s == "LINESTRING(0 0,1 1)|true;" ? "" : "got " + s;
    });
    check("geojson_inline", [] {
        auto r = read_ds("geojson",
                         R"({"type":"FeatureCollection","features":[{"type":"Feature","geometry":{"type":"Point","coordinates":[10,20]},"properties":{"k":"v"}}]})",
                         "k");
        std::string s = join(r);
        return s == "POINT(10 20)|v;" ? "" : "got " + s;
    });
    check("topojson_inline", [] {
        auto r = read_ds("topojson",
                         R"({"type":"Topology","objects":{"o":{"type":"GeometryCollection","geometries":[{"type":"Point","coordinates":[7,8],"properties":{"k":"t"}}]}},"arcs":[]})",
                         "k");
        std::string s = join(r);
        return s == "POINT(7 8)|t;" ? "" : "got " + s;
    });
    check("wkt_roundtrip", [] {
        mapnik::geometry::geometry<double> g;
        if (!mapnik::from_wkt("POLYGON((0 0,10 0,10 10,0 10,0 0))", g))
            return std::string("parse failed");
        std::string out;
        mapnik::util::to_wkt(out, g);
        return out == "POLYGON((0 0,10 0,10 10,0 10,0 0))" ? std::string() : "got " + out;
    });
    check("wkb_point", [] {
        // little-endian WKB POINT(1 2)
        const unsigned char wkb[] = {1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xf0, 0x3f, 0, 0, 0, 0, 0, 0, 0, 0x40};
        auto g = mapnik::geometry_utils::from_wkb(reinterpret_cast<char const*>(wkb), sizeof(wkb), mapnik::wkbGeneric);
        std::string out;
        mapnik::util::to_wkt(out, g);
        return out == "POINT(1 2)" ? std::string() : "got " + out;
    });
    check("expression_eval", [] {
        auto e = mapnik::parse_expression("[pop] > 100 and [name] = 'x'");
        mapnik::context_ptr ctx = std::make_shared<mapnik::context_type>();
        ctx->push("pop");
        ctx->push("name");
        auto f = mapnik::feature_factory::create(ctx, 1);
        f->put("pop", mapnik::value_integer(400));
        f->put("name", mapnik::value_unicode_string("x"));
        mapnik::attributes vars;
        auto v = mapnik::util::apply_visitor(
          mapnik::evaluate<mapnik::feature_impl, mapnik::value_type, mapnik::attributes>(*f, vars), *e);
        std::string s = mapnik::to_expression_string(*e);
        if (!v.to_bool())
            return std::string("evaluated false");
        return s == "(([pop]>100) and ([name]='x'))" ? std::string() : "string " + s;
    });
    check("load_map_string", [] {
        mapnik::Map m(10, 10);
        mapnik::load_map_string(m,
                                R"(<Map srs="epsg:4326" background-color="#ff0000"><Style name="s"><Rule><PointSymbolizer/></Rule></Style>)"
                                R"(<Layer name="l" srs="epsg:4326"><StyleName>s</StyleName><Datasource><Parameter name="type">csv</Parameter>)"
                                R"(<Parameter name="inline">x,y
5,6
</Parameter></Datasource></Layer></Map>)");
        std::ostringstream os;
        os << m.layers().size() << "," << m.styles().size() << "," << m.layers()[0].name() << ","
           << (m.background() ? m.background()->to_hex_string() : "none");
        return os.str() == "1,1,l,#ff0000" ? std::string() : "got " + os.str();
    });
    check("image_reader_png", [] {
        // 2x3 RGBA PNG, all pixels opaque red
        const unsigned char png[] = {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x03, 0x08, 0x06, 0x00, 0x00, 0x00, 0xb9, 0xea, 0xde, 0x81, 0x00, 0x00, 0x00, 0x11, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0, 0x1f, 0x84, 0x19, 0x30, 0x18, 0x00, 0xa1, 0x79, 0x0b, 0xf5, 0x4d, 0xc4, 0x9a, 0x07, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
        std::unique_ptr<mapnik::image_reader> r(mapnik::get_image_reader(reinterpret_cast<char const*>(png), sizeof(png)));
        if (!r)
            return std::string("no reader");
        std::ostringstream os;
        os << r->width() << "x" << r->height();
        return os.str() == "2x3" ? std::string() : "got " + os.str();
    });
    std::cout << "failures=" << failures << std::endl;
    return failures ? 1 : 0;
}
