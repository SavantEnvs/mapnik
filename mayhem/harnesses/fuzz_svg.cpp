// SVG marker parser (svg_parser::parse_from_string) + AGG rasterisation: the in-memory form of
// what svg2png does through marker_cache (no cache, so each input stands alone).
#include <mapnik/svg/svg_parser.hpp>
#include <mapnik/svg/svg_converter.hpp>
#include <mapnik/svg/svg_path_adapter.hpp>
#include <mapnik/svg/svg_path_attributes.hpp>
#include <mapnik/svg/svg_storage.hpp>
#include <mapnik/svg/svg_renderer_agg.hpp>
#include <mapnik/marker.hpp>
#include <mapnik/image.hpp>
#include "agg_rendering_buffer.h"
#include "agg_pixfmt_rgba.h"
#include "agg_renderer_base.h"
#include "agg_renderer_scanline.h"
#include "agg_rasterizer_scanline_aa.h"
#include "agg_scanline_u.h"
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string in(reinterpret_cast<const char*>(data), size);
    try
    {
        using pixfmt = agg::pixfmt_custom_blend_rgba<agg::comp_op_adaptor_rgba_pre<agg::rgba8, agg::order_rgba>,
                                                     agg::rendering_buffer>;
        using renderer_base = agg::renderer_base<pixfmt>;
        using renderer_solid = agg::renderer_scanline_aa_solid<renderer_base>;
        mapnik::svg_storage_type storage;
        mapnik::svg::vertex_stl_adapter<mapnik::svg::svg_path_storage> adapter(storage.source());
        mapnik::svg_path_adapter path(adapter);
        mapnik::svg::svg_converter_type converter(path, storage.svg_group());
        mapnik::svg::svg_parser parser(converter, false);
        parser.parse_from_string(in);
        mapnik::image_rgba8 image(64, 64, true, true);
        agg::rendering_buffer buffer(image.bytes(), image.width(), image.height(), image.row_size());
        pixfmt pixels(buffer);
        renderer_base base(pixels);
        agg::rasterizer_scanline_aa<> rasterizer;
        agg::scanline_u8 scanline;
        mapnik::svg::renderer_agg<mapnik::svg_path_adapter, mapnik::svg_attribute_type, renderer_solid, pixfmt>
          renderer(path, storage.svg_group());
        renderer.render(rasterizer, scanline, base, agg::trans_affine(), 1.0, {0, 0, 64, 64});
    }
    catch (std::exception const&)
    {}
    return 0;
}
