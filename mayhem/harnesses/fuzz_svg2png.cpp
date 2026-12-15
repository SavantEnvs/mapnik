// The svg2png utility's pipeline (utils/svg2png/svg2png.cpp) as a libFuzzer harness:
// marker_cache::find(<file>.svg) -> svg_parser::parse(file) -> bounding box/dimensions ->
// AGG render at the marker's own size -> demultiply_alpha -> PNG encode.
// The input is written to input.svg in a per-process scratch directory (fuzz::scratch_dir: mkdtemp
// under $TMPDIR, removed at exit) because marker_cache loads SVG markers from disk; the PNG is encoded to memory instead of being written next to the input.
#include "common.hpp"
#include <mapnik/mapnik.hpp>
#include <mapnik/debug.hpp>
#include <mapnik/marker.hpp>
#include <mapnik/marker_cache.hpp>
#include <mapnik/image_util.hpp>
#include <mapnik/svg/svg_path_adapter.hpp>
#include <mapnik/svg/svg_renderer_agg.hpp>
#include <mapnik/svg/svg_path_attributes.hpp>
#include <mapnik/util/variant.hpp>
#include "agg_rasterizer_scanline_aa.h"
#include "agg_basics.h"
#include "agg_rendering_buffer.h"
#include "agg_renderer_base.h"
#include "agg_pixfmt_rgba.h"
#include "agg_scanline_u.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>

namespace {

struct render_visitor
{
    void operator()(mapnik::marker_svg const& marker) const
    {
        using blender_type = agg::comp_op_adaptor_rgba_pre<agg::rgba8, agg::order_rgba>;
        using pixfmt = agg::pixfmt_custom_blend_rgba<blender_type, agg::rendering_buffer>;
        using renderer_base = agg::renderer_base<pixfmt>;
        using renderer_solid = agg::renderer_scanline_aa_solid<renderer_base>;
        agg::rasterizer_scanline_aa<> ras;
        agg::scanline_u8 sl;

        double w, h;
        std::tie(w, h) = marker.dimensions();
        if (w == 0 || h == 0)
        {
            auto b = marker.bounding_box();
            w = b.width();
            h = b.height();
        }
        if (!std::isfinite(w) || !std::isfinite(h))
            return;
        // svg2png sizes the image from the SVG; cap it so a huge width/height is not an OOM.
        double const sw = std::clamp(w, 0.0, 512.0);
        double const sh = std::clamp(h, 0.0, 512.0);
        int const ow = std::max(1, static_cast<int>(std::round(sw)));
        int const oh = std::max(1, static_cast<int>(std::round(sh)));
        mapnik::image_rgba8 im(ow, oh, true, true);
        agg::rendering_buffer buf(im.bytes(), im.width(), im.height(), im.row_size());
        pixfmt pixf(buf);
        renderer_base renb(pixf);
        mapnik::box2d<double> bbox = {0, 0, sw, sh};
        agg::trans_affine mtx = agg::trans_affine_translation(-0.5 * w, -0.5 * h);
        mtx.translate(0.5 * sw, 0.5 * sh);
        mapnik::svg::vertex_stl_adapter<mapnik::svg::svg_path_storage> stl(marker.get_data()->source());
        mapnik::svg::svg_path_adapter path(stl);
        mapnik::svg::renderer_agg<mapnik::svg_path_adapter, mapnik::svg_attribute_type, renderer_solid, pixfmt>
          r(path, marker.get_data()->svg_group());
        r.render(ras, sl, renb, mtx, 1.0, bbox);
        mapnik::demultiply_alpha(im);
        std::string png = mapnik::save_to_string(im, "png");
        (void)png;
    }
    template<typename T>
    void operator()(T const&) const
    {}
};

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    static bool init = [] {
        mapnik::setup();
        mapnik::logger::instance().set_severity(mapnik::logger::none);
        return true;
    }();
    (void)init;
    std::string const path = fuzz::write_scratch("input.svg", reinterpret_cast<char const*>(data), size);
    try
    {
        // update_cache=false, as svg2png: every input is parsed afresh from the file.
        auto marker = mapnik::marker_cache::instance().find(path, false, false);
        mapnik::util::apply_visitor(render_visitor{}, *marker);
    }
    catch (std::exception const&)
    {}
    return 0;
}
