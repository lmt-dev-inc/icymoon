#include "imgui_property_control.h"

#include <im3e/utils/core/color.h>
#include <im3e/utils/core/color_utils.h>
#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/core/types.h>
#include <im3e/utils/imgui_utils.h>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <numbers>

using namespace im3e;

namespace {

template <class T>
auto typeIndex()
{
    return std::type_index(typeid(T));
}

auto createReadOnlyScope(const IPropertyAccessor& property) -> UniquePtrWithDeleter<const void>
{
    if (property.isReadOnly())
    {
        ImGui::BeginDisabled();
        return {&property, [](auto*) { ImGui::EndDisabled(); }};
    }
    return {};
}

class ImguiBasePropertyControl : public IImguiPropertyControl
{
public:
    ImguiBasePropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : m_name(property->getName())
      , m_inputId(fmt::format("##{}", m_name))
      , m_property(property)
    {
    }

    void draw() final
    {
        if (auto property = m_property.lock())
        {
            drawControl(*property);
        }
    }

    auto getName() const -> std::string override { return m_name; }

protected:
    /// @brief Draw the control for the property, only called while the property is alive.
    virtual void drawControl(IPropertyAccessor& property) = 0;

    const std::string m_name;
    const std::string m_inputId;

private:
    std::weak_ptr<IPropertyAccessor> m_property;
};

struct ImguiVoidPropertyControl : public ImguiBasePropertyControl
{
    ImguiVoidPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
    {
    }

    void drawControl(IPropertyAccessor&) override {}
};

struct ImguiUnknownPropertyControl : public ImguiBasePropertyControl
{
    ImguiUnknownPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_typeName(property->getType().name())
    {
    }

    void drawControl(IPropertyAccessor&) override
    {
        ImGui::TextColored(ImVec4(1.0F, 0.0F, 0.0F, 1.0F), "Unknown property type: %s", m_typeName.c_str());
    }

    const std::string m_typeName;
};

class ImguiStringPropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiStringPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<std::string>(property->getAnyValue()))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (ImGui::InputText(m_inputId.c_str(), &m_value); ImGui::IsItemDeactivatedAfterEdit())
        {
            property.setAnyValue(m_value);
        }
        m_value = std::any_cast<std::string>(property.getAnyValue());
    }

private:
    std::string m_value;
};

class ImguiBoolPropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiBoolPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<bool>(property->getAnyValue()))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (ImGui::Checkbox(m_inputId.c_str(), &m_value))
        {
            property.setAnyValue(m_value);
        }
        m_value = std::any_cast<bool>(property.getAnyValue());
    }

private:
    bool m_value;
};

class ImguiInt32PropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiInt32PropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<int32_t>(property->getAnyValue()))
    {
        if (auto anyMinValueOpt = property->getAnyMinValue(); anyMinValueOpt.has_value())
        {
            m_minValue = std::any_cast<int32_t>(anyMinValueOpt.value());
        }
        if (auto anyMaxValueOpt = property->getAnyMaxValue(); anyMaxValueOpt.has_value())
        {
            m_maxValue = std::any_cast<int32_t>(anyMaxValueOpt.value());
        }
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (m_minValue.has_value() && m_maxValue.has_value())
        {
            if (ImGui::SliderInt(m_inputId.c_str(), &m_value, m_minValue.value(), m_maxValue.value()))
            {
                property.setAnyValue(static_cast<int32_t>(m_value));
            }
        }
        else
        {
            if (ImGui::DragInt(m_inputId.c_str(), &m_value); ImGui::IsItemDeactivatedAfterEdit())
            {
                property.setAnyValue(static_cast<int32_t>(m_value));
            }
        }
        m_value = std::any_cast<int32_t>(property.getAnyValue());
    }

private:
    int m_value{};
    std::optional<int> m_minValue{};
    std::optional<int> m_maxValue{};
};

class ImguiUint32PropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiUint32PropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<uint32_t>(property->getAnyValue()))
    {
        if (auto anyMinValueOpt = property->getAnyMinValue(); anyMinValueOpt.has_value())
        {
            m_minValue = std::any_cast<uint32_t>(anyMinValueOpt.value());
        }
        if (auto anyMaxValueOpt = property->getAnyMaxValue(); anyMaxValueOpt.has_value())
        {
            m_maxValue = std::any_cast<uint32_t>(anyMaxValueOpt.value());
        }
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (m_minValue.has_value() && m_maxValue.has_value())
        {
            if (ImGui::SliderInt(m_inputId.c_str(), &m_value, m_minValue.value(), m_maxValue.value()))
            {
                property.setAnyValue(static_cast<uint32_t>(m_value));
            }
        }
        else
        {
            if (ImGui::DragInt(m_inputId.c_str(), &m_value); ImGui::IsItemDeactivatedAfterEdit())
            {
                m_value = std::max(m_value, 0);
                property.setAnyValue(static_cast<uint32_t>(m_value));
            }
        }
        m_value = std::any_cast<uint32_t>(property.getAnyValue());
    }

private:
    int m_value{};
    std::optional<int> m_minValue;
    std::optional<int> m_maxValue;
};

class ImguiFloatPropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiFloatPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<float>(property->getAnyValue()))
    {
        if (auto anyMinValueOpt = property->getAnyMinValue(); anyMinValueOpt.has_value())
        {
            m_minValue = std::any_cast<float>(anyMinValueOpt.value());
        }
        if (auto anyMaxValueOpt = property->getAnyMaxValue(); anyMaxValueOpt.has_value())
        {
            m_maxValue = std::any_cast<float>(anyMaxValueOpt.value());
        }
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (m_minValue.has_value() && m_maxValue.has_value())
        {
            if (ImGui::SliderFloat(m_inputId.c_str(), &m_value, m_minValue.value(), m_maxValue.value()))
            {
                property.setAnyValue(m_value);
            }
        }
        else
        {
            if (ImGui::DragFloat(m_inputId.c_str(), &m_value, 0.1F, 0.0F, 0.0F, "%.3f");
                ImGui::IsItemDeactivatedAfterEdit())
            {
                property.setAnyValue(m_value);
            }
        }
        m_value = std::any_cast<float>(property.getAnyValue());
    }

private:
    float m_value{};
    std::optional<float> m_minValue{};
    std::optional<float> m_maxValue{};
};

class ImguiVec2PropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiVec2PropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<glm::vec2>(property->getAnyValue()))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (ImGui::DragFloat2(m_inputId.c_str(), glm::value_ptr(m_value), 0.1F))
        {
            property.setAnyValue(m_value);
        }
        m_value = std::any_cast<glm::vec2>(property.getAnyValue());
    }

private:
    glm::vec2 m_value;
};

class ImguiVec3PropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiVec3PropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<glm::vec3>(property->getAnyValue()))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (ImGui::DragFloat3(m_inputId.c_str(), glm::value_ptr(m_value), 0.1F))
        {
            property.setAnyValue(m_value);
        }
        m_value = std::any_cast<glm::vec3>(property.getAnyValue());
    }

private:
    glm::vec3 m_value;
};

class ImguiVec4PropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiVec4PropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_value(any_cast<glm::vec4>(property->getAnyValue()))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        if (ImGui::DragFloat4(m_inputId.c_str(), glm::value_ptr(m_value), 0.1F))
        {
            property.setAnyValue(m_value);
        }
        m_value = std::any_cast<glm::vec4>(property.getAnyValue());
    }

private:
    glm::vec4 m_value;
};

class ImguiQuatPropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiQuatPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_eulerAngles(_convertToEulerAngles(*property))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        constexpr auto MinAngle = -std::numbers::pi_v<float>;
        constexpr auto MaxAngle = std::numbers::pi_v<float>;

        if (ImGui::DragFloat3(m_inputId.c_str(), glm::value_ptr(m_eulerAngles), 0.01F, MinAngle, MaxAngle, "%.3f",
                              ImGuiSliderFlags_WrapAround))
        {
            property.setAnyValue(glm::quat(m_eulerAngles));
        }
        m_eulerAngles = _convertToEulerAngles(property);
    }

    auto getName() const -> std::string override { return fmt::format("{} [Euler angles]", m_name); }

private:
    auto _convertToEulerAngles(const IPropertyAccessor& property) const -> glm::vec3
    {
        const auto orientation = std::any_cast<glm::quat>(property.getAnyValue());
        return glm::eulerAngles(orientation);
    }

    glm::vec3 m_eulerAngles;
};

/// Colors are linear, but ImGui expects and shows sRGB-encoded values: the control edits the encoded color.
class ImguiColorPropertyControl : public ImguiBasePropertyControl
{
public:
    ImguiColorPropertyControl(const std::shared_ptr<IPropertyAccessor>& property)
      : ImguiBasePropertyControl(property)
      , m_srgbValue(color::convertLinearToSrgb(any_cast<Color>(property->getAnyValue())))
    {
    }

    void drawControl(IPropertyAccessor& property) override
    {
        auto readOnlyScope = createReadOnlyScope(property);
        const auto flags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float;
        if (ImGui::ColorEdit4(m_inputId.c_str(), glm::value_ptr(m_srgbValue), flags))
        {
            property.setAnyValue(color::convertSrgbToLinear(m_srgbValue));
        }
        m_srgbValue = color::convertLinearToSrgb(std::any_cast<Color>(property.getAnyValue()));
    }

private:
    glm::vec4 m_srgbValue;
};

using ControlFactoryFct =
    std::function<std::unique_ptr<IImguiPropertyControl>(const std::shared_ptr<IPropertyAccessor>&)>;

template <typename T, typename ControlType>
auto createControlFactory() -> std::pair<std::type_index, ControlFactoryFct>
{
    return {typeIndex<T>(), [](const auto& property) { return std::make_unique<ControlType>(property); }};
}

}  // namespace

auto im3e::createImguiPropertyControl(std::weak_ptr<IPropertyAccessor> property)
    -> std::unique_ptr<IImguiPropertyControl>
{
    const auto lockedProperty = throwIfArgNull(property.lock(), "Cannot create a control for an expired property");

    static const std::unordered_map<std::type_index, ControlFactoryFct> typeToValueControlFactory{
        createControlFactory<void, ImguiVoidPropertyControl>(),
        createControlFactory<std::string, ImguiStringPropertyControl>(),
        createControlFactory<bool, ImguiBoolPropertyControl>(),
        createControlFactory<int32_t, ImguiInt32PropertyControl>(),
        createControlFactory<uint32_t, ImguiUint32PropertyControl>(),
        createControlFactory<float, ImguiFloatPropertyControl>(),
        createControlFactory<glm::vec2, ImguiVec2PropertyControl>(),
        createControlFactory<glm::vec3, ImguiVec3PropertyControl>(),
        createControlFactory<glm::vec4, ImguiVec4PropertyControl>(),
        createControlFactory<glm::quat, ImguiQuatPropertyControl>(),
        createControlFactory<Color, ImguiColorPropertyControl>(),
    };

    auto itFind = typeToValueControlFactory.find(lockedProperty->getType());
    if (itFind != typeToValueControlFactory.end())
    {
        return itFind->second(lockedProperty);
    }
    return std::make_unique<ImguiUnknownPropertyControl>(lockedProperty);
}
