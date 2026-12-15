// In-memory image decoding: get_image_reader(data, size) sniffs PNG/JPEG/TIFF/WebP and reads it.
#include "common.hpp"
#include <mapnik/image_reader.hpp>
#include <mapnik/image_any.hpp>
#include <cstdint>
#include <exception>
#include <memory>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fuzz::init();
    try
    {
        std::unique_ptr<mapnik::image_reader> r(mapnik::get_image_reader(reinterpret_cast<char const*>(data), size));
        if (!r)
            return 0;
        unsigned w = r->width();
        unsigned h = r->height();
        (void)r->has_alpha();
        (void)r->bounding_box();
        if (w == 0 || h == 0)
            return 0;
        // read(x, y, w, h) decodes a caller-chosen window; keep it bounded so a tiny header
        // cannot make the harness itself allocate gigabytes.
        unsigned rw = w > 512 ? 512 : w;
        unsigned rh = h > 512 ? 512 : h;
        mapnik::image_any im = r->read(0, 0, rw, rh);
        (void)im.width();
    }
    catch (std::exception const&)
    {}
    return 0;
}
