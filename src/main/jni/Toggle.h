#pragma once
#include "AImGui/ImGui/imgui.h"

bool Toggle(const char* str_id, bool* v)
{
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    float height = 32.0f;
    float width  = height * 1.9f;
    float radius = height * 0.5f;

    ImGui::InvisibleButton(str_id, ImVec2(width, height));
    bool clicked = ImGui::IsItemClicked();
    if (clicked) *v = !*v;

    ImU32 col_bg = *v
        ? ImGui::GetColorU32(ImVec4(1.00f, 0.48f, 0.00f, 1.00f))
        : ImGui::GetColorU32(ImVec4(0.13f, 0.13f, 0.14f, 1.00f));

    draw_list->AddRectFilled(p, ImVec2(p.x + width, p.y + height), col_bg, radius);

    float circle_x = *v ? (p.x + width - radius) : (p.x + radius);
    draw_list->AddCircleFilled(ImVec2(circle_x, p.y + radius), radius - 2.5f, IM_COL32(255, 255, 255, 255));

    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (height - ImGui::GetFontSize()) * 0.5f);
    ImGui::Text("%s", str_id);

    return clicked;
}
