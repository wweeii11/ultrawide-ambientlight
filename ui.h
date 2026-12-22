#pragma once
#include "settings.h"
#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx11.h"

LRESULT UiWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, bool uiVisible);
void InitUI(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* device_context, AppSettings& settings);
void ShutdownUI();
void ResetUIInput(bool focused);
bool RenderUI(HWND hwnd, AppSettings& settings, HotkeyManager& hotkeyManager, UINT gameWidth, UINT gameHeight, bool resetPos, std::string log);
void UpdateWindowFlags(HWND hwnd, AppSettings& settings);