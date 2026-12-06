#include <im3e/shader/shader_reflection.h>

#include <fmt/format.h>
#include <fmt/ostream.h>

#include <ostream>

using namespace im3e;

auto im3e::operator<<(std::ostream& stream, ShaderStage stage) -> std::ostream&
{
    switch (stage)
    {
        case ShaderStage::Vertex: stream << "ShaderStage::Vertex"; break;
        case ShaderStage::Fragment: stream << "ShaderStage::Fragment"; break;
        case ShaderStage::Compute: stream << "ShaderStage::Compute"; break;
    }
    return stream;
}

auto im3e::operator<<(std::ostream& stream, const PushConstantRange& range) -> std::ostream&
{
    stream << fmt::format("PushConstantRange{{ .offset = {}, .size = {}, .shaderStages = {} }}", range.offset,
                          range.size, range.shaderStages.toBits());
    return stream;
}

auto im3e::operator<<(std::ostream& stream, const ShaderEntryPoint& entryPoint) -> std::ostream&
{
    stream << fmt::format("ShaderEntryPoint{{ .stage = {}, .name = {:?} }}", fmt::streamed(entryPoint.stage),
                          fmt::streamed(entryPoint.name));
    return stream;
}

auto im3e::operator<<(std::ostream& stream, const ShaderReflection& reflection) -> std::ostream&
{
    stream << "ShaderReflection{ .entryPoints = { ";
    auto separator = "";
    for (const auto& entryPoint : reflection.entryPoints)
    {
        stream << separator << entryPoint;
        separator = ", ";
    }
    stream << " }, ";
    stream << ".pushConstants = ";
    if (reflection.pushConstants.has_value())
    {
        stream << reflection.pushConstants.value();
    }
    else
    {
        stream << "none";
    }
    stream << " }";
    return stream;
}
