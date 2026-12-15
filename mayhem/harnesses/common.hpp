// Shared setup for the mapnik libFuzzer harnesses.
// With a static libmapnik the auto-setup object is not linked in, so mapnik::setup()
// must be called once to register the static input plugins and image readers.
#pragma once
#include <mapnik/mapnik.hpp>
#include <mapnik/datasource.hpp>
#include <mapnik/datasource_cache.hpp>
#include <mapnik/featureset.hpp>
#include <mapnik/feature.hpp>
#include <mapnik/query.hpp>
#include <mapnik/params.hpp>
#include <mapnik/util/geometry_to_wkt.hpp>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace fuzz {
// Per-process scratch directory for the harnesses whose input mapnik only reads from disk:
// mkdtemp under $TMPDIR (the current directory when unset), removed when the process exits.
// The path is deliberately leaked (never destroyed): the atexit cleanup is registered while it is
// being built, so it runs after any static destructor registered later and must not touch a
// destroyed object.
inline std::string const& scratch_dir()
{
    static std::string const& dir = *[] {
        char const* t = std::getenv("TMPDIR");
        std::string tmpl = std::string((t && *t) ? t : ".") + "/mapnik-fuzz-XXXXXX";
        if (!mkdtemp(tmpl.data()))
        {
            std::perror("mkdtemp");
            std::abort();
        }
        auto* leaked = new std::string(tmpl);
        std::atexit([] {
            std::error_code ec;
            std::filesystem::remove_all(scratch_dir(), ec);
        });
        return leaked;
    }();
    return dir;
}

// Write bytes to a file in the scratch directory, replacing what the previous input left there.
inline std::string write_scratch(std::string const& name, char const* data, std::size_t size)
{
    std::string const path = scratch_dir() + "/" + name;
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f)
    {
        std::perror(path.c_str());
        std::abort();
    }
    if (size)
        std::fwrite(data, 1, size, f);
    std::fclose(f);
    return path;
}

inline void init()
{
    static bool done = [] {
        mapnik::setup();
        return true;
    }();
    (void)done;
}

// Create a datasource from params and read every feature with every attribute.
inline void read_all(mapnik::parameters const& p)
{
    auto ds = mapnik::datasource_cache::instance().create(p);
    if (!ds)
        return;
    mapnik::query q(ds->envelope());
    auto const desc = ds->get_descriptor(); // returned by value: keep it alive
    for (auto const& a : desc.get_descriptors())
        q.add_property_name(a.get_name());
    auto fs = ds->features(q);
    if (!fs)
        return;
    std::size_t n = 0;
    while (auto f = fs->next())
    {
        std::string wkt;
        mapnik::util::to_wkt(wkt, f->get_geometry());
        (void)f->to_string();
        if (++n > 10000)
            break;
    }
}
} // namespace fuzz
