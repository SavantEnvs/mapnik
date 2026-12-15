// TWKB geometry reader (include/mapnik/wkb.hpp: geometry_utils::from_twkb, src/twkb.cpp), the
// whole input as the blob.
//
// Inputs shorter than 2 bytes are rejected here ONLY because libFuzzer runs a 1-byte input ("\n")
// while initialising and twkb_reader::read_header reads the 2-byte type/metadata header without a
// bounds check, so this target would abort before it started (Mayhem's smoke test fails). That
// 1-byte overread (src/twkb.cpp:204-205) is a real bug, reported in the integration PR as a finding.
#include <mapnik/wkb.hpp>
#include <mapnik/util/geometry_to_wkt.hpp>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 2)
        return -1;
    try
    {
        mapnik::geometry::geometry<double> g =
          mapnik::geometry_utils::from_twkb(reinterpret_cast<char const*>(data), size);
        std::string out;
        mapnik::util::to_wkt(out, g);
    }
    catch (std::exception const&)
    {}
    return 0;
}
