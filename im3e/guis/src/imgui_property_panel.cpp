#include "imgui_property_panel.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/imgui_utils.h>

#include <fmt/format.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

using namespace im3e;

namespace {

auto getPropertyControl(const std::shared_ptr<IPropertyAccessor>& pProperty,
                        ImguiPropertyPanel::PropertyControlMap& rPropertyControlMap) -> IImguiPropertyControl&
{
    auto itFind = rPropertyControlMap.find(pProperty);
    if (itFind == rPropertyControlMap.end())
    {
        itFind = rPropertyControlMap.emplace(pProperty, createImguiPropertyControl(pProperty)).first;
    }
    return *itFind->second;
}

/// @brief Shows the description of a property node as tooltip of the last item, preceded by the node's full name when
/// the name doesn't fit in its column.
void setNodeTooltip(const std::string& name, const std::string& description, bool isNameTruncated)
{
    if (isNameTruncated)
    {
        ImGui::SetItemTooltip("%s%s%s", name.c_str(), description.empty() ? "" : "\n\n", description.c_str());
    }
    else if (!description.empty())
    {
        ImGui::SetItemTooltip("%s", description.c_str());
    }
}

/// @brief Space around the boxes of root groups: between the boxes, and between the boxes and the panel's edges.
auto getSectionMargin() -> float
{
    return ImGui::GetFontSize() * 0.5F;
}

/// @brief Space between the edges of the boxes of root groups and their content.
auto getBoxPadding() -> float
{
    return ImGui::GetFontSize() * 0.5F;
}

/// @brief Space between the start of an unframed tree node and the left edge of its arrow. The arrow is centered in a
/// box one font size wide, drawn after FramePadding.x. ImGui::RenderArrow draws it with a radius of 0.4 font size
/// scaled by 0.7, and the open arrow, the widest, spans cos(30°) of the radius on each side of its center.
auto getArrowLeftMargin() -> float
{
    const auto arrowHalfWidth = ImGui::GetFontSize() * 0.4F * 0.7F * 0.866F;
    return ImGui::GetStyle().FramePadding.x + ImGui::GetFontSize() * 0.5F - arrowHalfWidth;
}

/// @brief Background of the rows of root groups. Rows touch each other, so the rows of a root group form a box, which
/// separates it from the other root groups, as Blender's panels do.
auto getRootGroupBackgroundColor() -> ImU32
{
    return ImGui::GetColorU32(ImGuiCol_FrameBg, 0.4F);
}

/// @brief Soft highlight of the headers of root groups, drawn over the background of their box.
auto getRootGroupHeaderColor() -> ImU32
{
    return ImGui::GetColorU32(ImGuiCol_Header, 0.5F);
}

/// @brief Color of the underline of the headers of nested groups.
auto getHeaderUnderlineColor() -> ImU32
{
    return ImGui::GetColorU32(ImGuiCol_Border, 0.6F);
}

/// @brief Draws a horizontal line at the bottom of a group's header, from the left edge of its arrow to the right edge
/// of the table.
/// @param[in] startX Horizontal position of the left edge of the header's arrow.
/// @param[in] rHeaderMax Bottom right corner of the header, spanning all columns.
void drawHeaderUnderline(float startX, const ImVec2& rHeaderMax)
{
    // The line crosses both columns, while the current column clips drawing to its own width. Replace the clip
    // rectangle by one spanning the line horizontally, and keep the vertical clipping of the window, for scrolling:
    auto* pDrawList = ImGui::GetWindowDrawList();
    pDrawList->PushClipRect(ImVec2(startX, pDrawList->GetClipRectMin().y),
                            ImVec2(rHeaderMax.x, pDrawList->GetClipRectMax().y), false);

    // On the last pixel row of the header, centered on the pixel so that the 1 pixel line is sharp:
    const auto pixelY = std::floor(rHeaderMax.y) - 0.5F;
    pDrawList->AddLine(ImVec2(startX, pixelY), ImVec2(rHeaderMax.x, pixelY), getHeaderUnderlineColor());
    pDrawList->PopClipRect();
}

/// @brief Adds an empty row, without background, to separate the boxes of root groups.
void addSectionSpacing()
{
    ImGui::TableNextRow(ImGuiTableRowFlags_None, getSectionMargin());
}

/// @brief Adds an empty row with the background of the boxes, at the top and bottom of their content.
void addBoxPadding()
{
    // With the cell padding of the next or previous row, the space is at least the box padding. An empty row is at
    // least as high as its own cell padding, above and below:
    ImGui::TableNextRow(ImGuiTableRowFlags_None, getBoxPadding() - ImGui::GetStyle().CellPadding.y);
    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, getRootGroupBackgroundColor());
}

auto isGroup(const IPropertyNode& rNode) -> bool
{
    return dynamic_cast<const IPropertyGroupAccessor*>(&rNode) != nullptr;
}

void drawPropertyRow(IPropertyAccessor& rProperty, IImguiPropertyControl& rPropertyControl)
{
    // Names are right-aligned, next to their controls, so that the eye doesn't travel across the name column. A name
    // that doesn't fit is left-aligned, so that its start stays visible:
    const auto name = rPropertyControl.getName();
    const auto nameWidth = ImGui::CalcTextSize(name.c_str()).x;
    const auto availableWidth = ImGui::GetContentRegionAvail().x;
    const auto isNameTruncated = nameWidth > availableWidth;
    if (!isNameTruncated)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availableWidth - nameWidth);
    }
    ImGui::Text("%s", name.c_str());
    setNodeTooltip(name, rProperty.getDescription(), isNameTruncated);

    ImGui::TableSetColumnIndex(1);

    ImGui::SetNextItemWidth(-FLT_MIN);
    rPropertyControl.draw();
}

/// @param[in] depth Depth of the node in the tree: 0 for the children of the panel's group.
void drawProperty(const std::shared_ptr<IPropertyNode>& pNode, uint32_t depth,
                  ImguiPropertyPanel::PropertyControlMap& rPropertyControlMap)
{
    ImGui::PushID(static_cast<int>(reinterpret_cast<intptr_t>(pNode.get())));
    ImguiScope idScope(&ImGui::PopID);

    auto pPropertyGroup = std::dynamic_pointer_cast<IPropertyGroupAccessor>(pNode);
    const auto isRootGroup = pPropertyGroup && depth == 0U;

    // Root group headers fill their row, without cell padding, so that they are highlighted over the full height of
    // their row while hovered. The padding is read by TableNextRow, which is the only call that needs it:
    if (isRootGroup)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ImGui::GetStyle().CellPadding.x, 0.0F));
    }
    ImGui::TableNextRow();
    if (isRootGroup)
    {
        ImGui::PopStyleVar();
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, getRootGroupHeaderColor());
    }

    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();

    // All rows below the root level are in a root group:
    if (depth > 0U || pPropertyGroup)
    {
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, getRootGroupBackgroundColor());
    }

    if (pPropertyGroup)
    {
        // The header is moved left so that its arrow starts where the content of its box starts, rather than after
        // the margin of the tree node:
        const auto contentStart = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(contentStart.x - getArrowLeftMargin(), contentStart.y));

        // Headers are taller than properties: root group headers are the title of their box, with the box padding
        // above and below, and nested group headers leave space between their text and their underline. With the
        // FramePadding flag, tree nodes take their height from FramePadding.y. Unframed tree nodes spanning all
        // columns are filled while hovered, over their full height, which shows they can be clicked:
        const auto& rStyle = ImGui::GetStyle();
        const auto extraPaddingY = isRootGroup ? getBoxPadding() : rStyle.CellPadding.y;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                            ImVec2(rStyle.FramePadding.x, rStyle.FramePadding.y + extraPaddingY));

        const auto& name = pPropertyGroup->getName();
        const auto treeNodeId = fmt::format("{}##header", name);
        const auto treeNodeFlags =
            ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding;
        ImguiScope treeNode(ImGui::TreeNodeEx(treeNodeId.c_str(), treeNodeFlags, "%s", name.c_str()),
                            &ImGui::TreePop);
        ImGui::PopStyleVar();
        setNodeTooltip(name, pPropertyGroup->getDescription(), false);

        // Root group headers are highlighted. Nested group headers are underlined, which separates them from the
        // properties of their parent group without adding another color:
        if (!isRootGroup)
        {
            drawHeaderUnderline(contentStart.x, ImGui::GetItemRectMax());
        }

        if (treeNode.isOpen())
        {
            const auto children = pPropertyGroup->getChildren();
            const auto hasChildren =
                std::ranges::any_of(children, [](const auto& rpChild) { return !rpChild.expired(); });
            if (isRootGroup && hasChildren)
            {
                addBoxPadding();
            }
            for (const auto& rpChild : children)
            {
                if (auto pChild = rpChild.lock())
                {
                    drawProperty(pChild, depth + 1U, rPropertyControlMap);
                }
            }
            if (isRootGroup && hasChildren)
            {
                addBoxPadding();
            }
        }
    }
    else if (auto pProperty = std::dynamic_pointer_cast<IPropertyAccessor>(pNode))
    {
        drawPropertyRow(*pProperty, getPropertyControl(pProperty, rPropertyControlMap));
    }
    else
    {
        throw std::logic_error(
            fmt::format("Cannot draw property node \"{}\": unsupported node type", pNode->getName()));
    }
}

auto getGroupName(const std::weak_ptr<IPropertyGroupAccessor>& rpPropertyGroup) -> std::string
{
    auto pPropertyGroup = rpPropertyGroup.lock();
    throwIfArgNull(pPropertyGroup, "ImguiPropertyPanel requires a PropertyGroup");
    return pPropertyGroup->getName();
}

}  // namespace

ImguiPropertyPanel::ImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> pPropertyGroup)
  : m_pPropertyGroup(std::move(pPropertyGroup))
  , m_name(getGroupName(m_pPropertyGroup))
{
}

void ImguiPropertyPanel::draw(const ICommandBuffer&)
{
    // Controls of destroyed properties are no longer needed:
    std::erase_if(m_pPropertyControlMap, [](const auto& rEntry) { return rEntry.first.expired(); });

    auto pPropertyGroup = m_pPropertyGroup.lock();
    if (!pPropertyGroup)
    {
        return;
    }

    constexpr auto ColumnCount = 2;
    // PadOuterX adds the cell padding between the edges of the boxes and their content:
    constexpr auto TableFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchSame |
                                ImGuiTableFlags_NoBordersInBodyUntilResize | ImGuiTableFlags_PadOuterX;

    // The panel has no window padding: the table is inset by the section margin, on every side:
    const auto margin = getSectionMargin();
    ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + margin, ImGui::GetCursorPosY() + margin));
    const ImVec2 tableSize(-margin, 0.0F);

    // The horizontal cell padding of a table is read by BeginTable: it pads the boxes, and separates the two columns.
    // Nested groups are indented by about one arrow, smaller than the default indentation, as property trees can be
    // deep:
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(getBoxPadding(), ImGui::GetStyle().CellPadding.y));
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, ImGui::GetFontSize());
    ImguiScope styleScope([] { ImGui::PopStyleVar(2); });

    const auto tableId = fmt::format("{}##table", reinterpret_cast<intptr_t>(this));
    ImguiScope table(ImGui::BeginTable(tableId.c_str(), ColumnCount, TableFlags, tableSize), &ImGui::EndTable);
    if (table.isOpen())
    {
        // The "Value" column is wider than the "Name" column, as values such as vectors have several fields:
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.0F);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 1.3F);

        // Root groups are boxes, separated from the other root nodes by some spacing:
        auto isFirstNode = true;
        auto wasGroup = false;
        for (const auto& rpChild : pPropertyGroup->getChildren())
        {
            if (auto pChild = rpChild.lock())
            {
                const auto isChildGroup = isGroup(*pChild);
                if (!isFirstNode && (isChildGroup || wasGroup))
                {
                    addSectionSpacing();
                }
                drawProperty(pChild, 0U, m_pPropertyControlMap);
                isFirstNode = false;
                wasGroup = isChildGroup;
            }
        }
    }
}

auto im3e::createImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> pPropertyGroup) -> std::shared_ptr<IGuiPanel>
{
    return std::make_shared<ImguiPropertyPanel>(std::move(pPropertyGroup));
}
