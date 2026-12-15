// Filter/expression grammar: parse_expression + to_expression_string + evaluate against a feature.
#include "common.hpp"
#include <mapnik/expression.hpp>
#include <mapnik/expression_evaluator.hpp>
#include <mapnik/expression_string.hpp>
#include <mapnik/feature_factory.hpp>
#include <mapnik/unicode.hpp>
#include <mapnik/value.hpp>
#include <mapnik/attribute.hpp>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string in(reinterpret_cast<const char*>(data), size);
    try
    {
        mapnik::expression_ptr e = mapnik::parse_expression(in);
        if (!e)
            return 0;
        (void)mapnik::to_expression_string(*e);
        mapnik::context_ptr ctx = std::make_shared<mapnik::context_type>();
        ctx->push("name");
        ctx->push("pop");
        ctx->push("area");
        mapnik::feature_ptr f = mapnik::feature_factory::create(ctx, 1);
        mapnik::transcoder tr("utf-8");
        f->put("name", tr.transcode("Zurich"));
        f->put("pop", mapnik::value_integer(400000));
        f->put("area", 87.88);
        mapnik::attributes vars;
        vars["zoom"] = mapnik::value_integer(10);
        (void)mapnik::util::apply_visitor(
          mapnik::evaluate<mapnik::feature_impl, mapnik::value_type, mapnik::attributes>(*f, vars),
          *e);
    }
    catch (std::exception const&)
    {}
    return 0;
}
