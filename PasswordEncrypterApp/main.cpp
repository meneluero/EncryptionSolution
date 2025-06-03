#include "EncryptorFactory.h"
#include "CaesarEncryptor.h"
#include "VigenereEncryptor.h"
#include <iostream>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <functional>
#include <iomanip>
#include <sstream>
#include <random>

static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static void RenderSpinner(const char* label, float radius = 16.0f) {
    static float rotation = 0.0f;
    rotation += ImGui::GetIO().DeltaTime * 4.0f;

    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 center = ImVec2(pos.x + radius, pos.y + radius);

    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    const int segments = 30;
    const float thickness = 3.0f;
    const ImU32 color = ImGui::GetColorU32(ImGuiCol_ButtonHovered);
    const float angleStep = 2.0f * 3.14159f / segments;

    float prev_x = center.x + cosf(rotation) * radius;
    float prev_y = center.y + sinf(rotation) * radius;
    for (int i = 1; i < segments * 0.75f; ++i) {
        float angle = rotation + i * angleStep;
        float x = center.x + cosf(angle) * radius;
        float y = center.y + sinf(angle) * radius;
        draw_list->AddLine(ImVec2(prev_x, prev_y), ImVec2(x, y), color, thickness);
        prev_x = x;
        prev_y = y;
    }

    ImGui::Dummy(ImVec2(radius * 2, radius * 2));

    if (label && *label) {
        ImGui::SameLine();
        ImGui::Text("%s", label);
    }
}

static void RenderAlgorithmCard(const char* label, const char* desc, EncryptionAlgorithm algo, EncryptionAlgorithm& current, std::function<void()> onSelect) {
    bool selected = (current == algo);
    if (selected) ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.2f, 0.4f, 0.8f, 0.3f));
    ImGui::BeginChild(label, ImVec2(-1, 70), true);
    if (ImGui::RadioButton(label, selected)) {
        current = algo;
        onSelect();
    }
    ImGui::Text("%s", desc);
    ImGui::EndChild();
    if (selected) ImGui::PopStyleColor();
}

class KeyGenerator {
public:
    static std::string GenerateCaesarKey() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<> dis(1, 25);
        return std::to_string(dis(gen));
    }

    static std::string GenerateVigenereKey() {
        static const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<> charDis(0, 25);
        static std::uniform_int_distribution<> lenDis(3, 10);

        int keyLen = lenDis(gen);
        std::string result;
        result.reserve(keyLen);

        for (int i = 0; i < keyLen; ++i) {
            result += chars[charDis(gen)];
        }
        return result;
    }
};

class EncryptionApp {
private:
    std::unique_ptr<Encryptor> m_encryptor;
    EncryptionAlgorithm m_currentAlgorithm;

    static constexpr size_t INPUT_BUFFER_SIZE = 4096;
    static constexpr size_t KEY_BUFFER_SIZE = 256;
    static constexpr size_t OUTPUT_BUFFER_SIZE = 4096;
    static constexpr size_t FILENAME_BUFFER_SIZE = 256;
    static constexpr int MAX_CAESAR_SHIFT = 25;

    char m_inputBuffer[INPUT_BUFFER_SIZE] = "";
    char m_keyBuffer[KEY_BUFFER_SIZE] = "";
    char m_outputBuffer[OUTPUT_BUFFER_SIZE] = "";
    char m_filenameBuffer[FILENAME_BUFFER_SIZE] = "encrypted_data.txt";

    std::string m_statusMessage = "Ready";
    ImVec4 m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);

    float m_progressBarValue = 0.0f;
    bool m_isProcessing = false;
    int m_selectedTheme = 0;

public:
    EncryptionApp() : m_currentAlgorithm(EncryptionAlgorithm::Caesar) {
        UpdateEncryptor();
        SetupModernStyle(m_selectedTheme);
    }

    void SetupModernStyle(int theme) {
        ImGuiStyle& style = ImGui::GetStyle();
        ImVec4* colors = style.Colors;

        if (theme == 0) {
            colors[ImGuiCol_Text] = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
            colors[ImGuiCol_TextDisabled] = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
            colors[ImGuiCol_WindowBg] = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
            colors[ImGuiCol_ChildBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
            colors[ImGuiCol_PopupBg] = ImVec4(0.08f, 0.08f, 0.08f, 0.94f);
            colors[ImGuiCol_FrameBg] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
            colors[ImGuiCol_FrameBgHovered] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
            colors[ImGuiCol_FrameBgActive] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
            colors[ImGuiCol_Button] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
            colors[ImGuiCol_ButtonHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
            colors[ImGuiCol_ButtonActive] = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
            colors[ImGuiCol_Header] = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
            colors[ImGuiCol_HeaderHovered] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
            colors[ImGuiCol_HeaderActive] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
            colors[ImGuiCol_Separator] = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
            colors[ImGuiCol_SeparatorHovered] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
            colors[ImGuiCol_SeparatorActive] = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
            colors[ImGuiCol_Tab] = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
            colors[ImGuiCol_TabHovered] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
            colors[ImGuiCol_TabActive] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
            colors[ImGuiCol_TabUnfocused] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
            colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
            colors[ImGuiCol_ScrollbarBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
            colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
            colors[ImGuiCol_CheckMark] = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);
            colors[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
            colors[ImGuiCol_SliderGrabActive] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
            colors[ImGuiCol_PlotHistogram] = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
            colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.70f, 0.70f, 0.70f, 1.00f);
            colors[ImGuiCol_ResizeGrip] = ImVec4(0.30f, 0.30f, 0.30f, 0.25f);
            colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.40f, 0.40f, 0.40f, 0.67f);
            colors[ImGuiCol_ResizeGripActive] = ImVec4(0.50f, 0.50f, 0.50f, 0.95f);
            colors[ImGuiCol_MenuBarBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
            colors[ImGuiCol_TitleBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
            colors[ImGuiCol_TitleBgActive] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
            colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
        }
        else if (theme == 1) {
            colors[ImGuiCol_Text] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
            colors[ImGuiCol_TextDisabled] = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
            colors[ImGuiCol_WindowBg] = ImVec4(0.94f, 0.94f, 0.96f, 1.00f);
            colors[ImGuiCol_ChildBg] = ImVec4(0.92f, 0.92f, 0.94f, 1.00f);
            colors[ImGuiCol_PopupBg] = ImVec4(0.95f, 0.95f, 0.97f, 0.98f);

            colors[ImGuiCol_FrameBg] = ImVec4(0.88f, 0.88f, 0.90f, 1.00f);
            colors[ImGuiCol_FrameBgHovered] = ImVec4(0.78f, 0.84f, 0.94f, 1.00f);
            colors[ImGuiCol_FrameBgActive] = ImVec4(0.65f, 0.75f, 0.90f, 1.00f);

            colors[ImGuiCol_Button] = ImVec4(0.82f, 0.86f, 0.94f, 1.00f);
            colors[ImGuiCol_ButtonHovered] = ImVec4(0.72f, 0.80f, 0.92f, 1.00f);
            colors[ImGuiCol_ButtonActive] = ImVec4(0.64f, 0.74f, 0.90f, 1.00f);

            colors[ImGuiCol_Header] = ImVec4(0.80f, 0.80f, 0.85f, 1.00f);
            colors[ImGuiCol_HeaderHovered] = ImVec4(0.70f, 0.75f, 0.90f, 1.00f);
            colors[ImGuiCol_HeaderActive] = ImVec4(0.60f, 0.70f, 0.85f, 1.00f);

            colors[ImGuiCol_Separator] = ImVec4(0.65f, 0.65f, 0.70f, 1.00f);
            colors[ImGuiCol_SeparatorHovered] = ImVec4(0.60f, 0.70f, 0.85f, 1.00f);
            colors[ImGuiCol_SeparatorActive] = ImVec4(0.55f, 0.65f, 0.85f, 1.00f);

            colors[ImGuiCol_Tab] = ImVec4(0.84f, 0.84f, 0.90f, 1.00f);
            colors[ImGuiCol_TabHovered] = ImVec4(0.72f, 0.80f, 0.94f, 1.00f);
            colors[ImGuiCol_TabActive] = ImVec4(0.76f, 0.82f, 0.92f, 1.00f);
            colors[ImGuiCol_TabUnfocused] = ImVec4(0.86f, 0.86f, 0.88f, 1.00f);
            colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.82f, 0.82f, 0.88f, 1.00f);

            colors[ImGuiCol_ScrollbarBg] = ImVec4(0.92f, 0.92f, 0.92f, 1.00f);
            colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.75f, 0.75f, 0.75f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.65f, 0.65f, 0.75f, 1.00f);
            colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.55f, 0.55f, 0.70f, 1.00f);

            colors[ImGuiCol_CheckMark] = ImVec4(0.10f, 0.40f, 0.85f, 1.00f);
            colors[ImGuiCol_SliderGrab] = ImVec4(0.70f, 0.70f, 0.85f, 1.00f);
            colors[ImGuiCol_SliderGrabActive] = ImVec4(0.60f, 0.60f, 0.90f, 1.00f);

            colors[ImGuiCol_ResizeGrip] = ImVec4(0.65f, 0.65f, 0.75f, 0.25f);
            colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.55f, 0.60f, 0.80f, 0.60f);
            colors[ImGuiCol_ResizeGripActive] = ImVec4(0.45f, 0.55f, 0.80f, 0.90f);

            colors[ImGuiCol_PlotHistogram] = ImVec4(0.60f, 0.60f, 0.70f, 1.00f);
            colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.50f, 0.50f, 0.65f, 1.00f);

            colors[ImGuiCol_MenuBarBg] = ImVec4(0.90f, 0.90f, 0.92f, 1.00f);
            colors[ImGuiCol_TitleBg] = ImVec4(0.88f, 0.88f, 0.90f, 1.00f);
            colors[ImGuiCol_TitleBgActive] = ImVec4(0.76f, 0.80f, 0.90f, 1.00f);
            colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.90f, 0.90f, 0.92f, 1.00f);

        }
        style.WindowRounding = 12.0f;
        style.FrameRounding = 8.0f;
        style.WindowPadding = ImVec2(12.0f, 12.0f);
        style.FramePadding = ImVec2(5.0f, 3.0f);
        style.ItemSpacing = ImVec2(12.0f, 8.0f);
        style.ScrollbarRounding = 8.0f;
        style.GrabRounding = 8.0f;
    }

    void RenderMenuBar() {
        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New")) ClearAll();
                if (ImGui::MenuItem("Open")) LoadFromFile();
                if (ImGui::MenuItem("Save")) SaveToFile();
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Theme")) {
                if (ImGui::MenuItem("Dark", nullptr, m_selectedTheme == 0)) {
                    m_selectedTheme = 0;
                    ImGui::StyleColorsDark();
                    SetupModernStyle(m_selectedTheme);
                }
                if (ImGui::MenuItem("Light", nullptr, m_selectedTheme == 1)) {
                    m_selectedTheme = 1;
                    ImGui::StyleColorsLight();
                    SetupModernStyle(m_selectedTheme);
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }
    }

    void RenderProgressBar() {
        if (m_isProcessing) {
            ImGui::Text("Processing...");
            ImGui::SameLine();
            RenderSpinner("", 8.0f);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.4f, 0.7f, 1.0f, 1.0f));
            ImGui::ProgressBar(m_progressBarValue, ImVec2(-1.0f, 0.0f));
            ImGui::PopStyleColor();
            m_progressBarValue += ImGui::GetIO().DeltaTime * 2.0f;
            if (m_progressBarValue >= 1.0f) {
                m_progressBarValue = 0.0f;
                m_isProcessing = false;
            }
        }
    }

    void UpdateEncryptor() {
        try {
            m_encryptor = EncryptorFactory::Create(m_currentAlgorithm);
            m_statusMessage = "Encryptor updated successfully";
            m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
        }
        catch (const std::exception& e) {
            m_statusMessage = "Error: " + std::string(e.what());
            m_statusColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    void Render() {
        ImGui::Begin("Modern Encryption Tool", nullptr, ImGuiWindowFlags_MenuBar);
        RenderMenuBar();
        ImGui::Dummy(ImVec2(0, 10));
        ImGui::Text("Secure Text Encryption");
        ImGui::TextColored(ImVec4(0.26f, 0.53f, 0.96f, 1.0f), "Protect your data with advanced encryption");
        ImGui::Dummy(ImVec2(0, 10));
        ImGui::Text("Select Encryption Method:");
        ImGui::Columns(2, "AlgoColumns", false);

        RenderAlgorithmCard("Caesar Cipher", "Classic shift cipher", EncryptionAlgorithm::Caesar, m_currentAlgorithm, [this]() { UpdateEncryptor(); });
        ImGui::NextColumn();
        RenderAlgorithmCard("Vigenere Cipher", "Classical polyalphabetic cipher", EncryptionAlgorithm::Vigenere, m_currentAlgorithm, [this]() { UpdateEncryptor(); });
        ImGui::Columns(1);

        if (ImGui::BeginTabBar("MainTabs")) {
            if (ImGui::BeginTabItem("Encrypt/Decrypt")) {
                ImGui::Text("Input Text:");
                ImGui::InputTextMultiline("##input", m_inputBuffer, sizeof(m_inputBuffer), ImVec2(-1, 100));
                ImGui::Text("Encryption Key:");
                ImGui::PushItemWidth(-1);
                if (m_currentAlgorithm == EncryptionAlgorithm::Caesar) {
                    ImGui::InputText("##key", m_keyBuffer, sizeof(m_keyBuffer), ImGuiInputTextFlags_CharsDecimal);
                    ImGui::SameLine();
                    if (ImGui::Button("Random##caesar")) {
                        std::string key = KeyGenerator::GenerateCaesarKey();
                        std::strncpy(m_keyBuffer, key.c_str(), KEY_BUFFER_SIZE - 1);
                        m_keyBuffer[KEY_BUFFER_SIZE - 1] = '\0';
                    }
                    ImGui::TextColored(ImVec4(0.26f, 0.53f, 0.96f, 1.0f), "Enter a number (1-25)");
                }
                else {
                    ImGui::InputText("##key", m_keyBuffer, sizeof(m_keyBuffer));
                    ImGui::SameLine();
                    if (ImGui::Button("Random##vigenere")) {
                        std::string key = KeyGenerator::GenerateVigenereKey();
                        std::strncpy(m_keyBuffer, key.c_str(), KEY_BUFFER_SIZE - 1);
                        m_keyBuffer[KEY_BUFFER_SIZE - 1] = '\0';
                    }
                    ImGui::TextColored(ImVec4(0.26f, 0.53f, 0.96f, 1.0f), "Enter letters only (e.g., CRYPTO)");
                }
                ImGui::PopItemWidth();
                ImGui::Spacing();
                ImVec2 buttonSize(120, 35);
                if (ImGui::Button("Encrypt", buttonSize)) PerformEncryption();
                ImGui::SameLine();
                if (ImGui::Button("Decrypt", buttonSize)) PerformDecryption();
                ImGui::SameLine();
                if (ImGui::Button("Clear", buttonSize)) ClearAll();
                RenderProgressBar();
                ImGui::Spacing();
                ImGui::Text("Output:");
                ImGui::InputTextMultiline("##output", m_outputBuffer, sizeof(m_outputBuffer), ImVec2(-1, 100), ImGuiInputTextFlags_ReadOnly);
                if (ImGui::Button("Copy to Input")) {
                    size_t outputLen = std::strlen(m_outputBuffer);
                    if (outputLen >= INPUT_BUFFER_SIZE) {
                        m_statusMessage = "Output too large to copy to input";
                        m_statusColor = ImVec4(1.0f, 0.5f, 0.0f, 1.0f);
                    }
                    else {
                        std::strncpy(m_inputBuffer, m_outputBuffer, INPUT_BUFFER_SIZE - 1);
                        m_inputBuffer[INPUT_BUFFER_SIZE - 1] = '\0';
                    }
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("File Operations")) {
                ImGui::Text("File Management:");
                ImGui::InputText("Filename", m_filenameBuffer, sizeof(m_filenameBuffer));
                ImVec2 fileButtonSize(150, 35);
                if (ImGui::Button("Save to File", fileButtonSize)) SaveToFile();
                ImGui::SameLine();
                if (ImGui::Button("Load from File", fileButtonSize)) LoadFromFile();
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.26f, 0.53f, 0.96f, 1.0f), "Tip: Save encrypted data to preserve it between sessions");
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Analytics")) {
                ImGui::Text("Statistics");
                ImGui::Separator();
                ImGui::Text("Input Length: %zu characters", strlen(m_inputBuffer));
                ImGui::Text("Output Length: %zu characters", strlen(m_outputBuffer));
                ImGui::Text("Key Length: %zu characters", strlen(m_keyBuffer));
                ImGui::Spacing();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::Separator();
        ImGui::TextColored(m_statusColor, "%s", m_statusMessage.c_str());
        ImGui::End();
    }

private:
    void ValidateInput() const {
        if (m_keyBuffer[0] == '\0') {
            throw std::invalid_argument("Key cannot be empty");
        }
        if (m_inputBuffer[0] == '\0') {
            throw std::invalid_argument("Input text cannot be empty");
        }
    }

    void PerformEncryption() {
        m_isProcessing = true;
        m_progressBarValue = 0.0f;
        try {
            ValidateInput();
            if (m_keyBuffer[0] == '\0') throw std::invalid_argument("Key cannot be empty");
            if (m_inputBuffer[0] == '\0') throw std::invalid_argument("Input text cannot be empty");

            std::string input(m_inputBuffer);
            std::string key(m_keyBuffer);
            std::string result = m_encryptor->Encrypt(input, key);

            std::string displayResult;
            displayResult.reserve(result.length() * 4);

            for (unsigned char c : result) {
                if (std::isprint(c)) {
                    displayResult += c;
                }
                else {
                    std::ostringstream oss;
                    oss << "\\x" << std::hex << std::setfill('0') << std::setw(2) << static_cast<unsigned int>(c);
                    displayResult += oss.str();
                }
            }

            if (displayResult.length() >= OUTPUT_BUFFER_SIZE) {
                throw std::runtime_error("Output too large for buffer");
            }
            std::strncpy(m_outputBuffer, displayResult.c_str(), OUTPUT_BUFFER_SIZE - 1);
            m_outputBuffer[OUTPUT_BUFFER_SIZE - 1] = '\0';

            m_statusMessage = "Encryption successful";
            m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
        }
        catch (const std::exception& e) {
            m_statusMessage = "Encryption error: " + std::string(e.what());
            m_statusColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    void PerformDecryption() {
        m_isProcessing = true;
        m_progressBarValue = 0.0f;
        try {
            ValidateInput();
            if (m_keyBuffer[0] == '\0') throw std::invalid_argument("Key cannot be empty");
            if (m_inputBuffer[0] == '\0') throw std::invalid_argument("Input text cannot be empty");

            std::string input(m_inputBuffer);
            std::string key(m_keyBuffer);
            std::string result = m_encryptor->Decrypt(input, key);

            if (result.length() >= OUTPUT_BUFFER_SIZE) {
                throw std::runtime_error("Output too large for buffer");
            }
            std::strncpy(m_outputBuffer, result.c_str(), OUTPUT_BUFFER_SIZE - 1);
            m_outputBuffer[OUTPUT_BUFFER_SIZE - 1] = '\0';

            m_statusMessage = "Decryption successful";
            m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
        }
        catch (const std::exception& e) {
            m_statusMessage = "Decryption error: " + std::string(e.what());
            m_statusColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    void ClearAll() {
        memset(m_inputBuffer, 0, sizeof(m_inputBuffer));
        memset(m_keyBuffer, 0, sizeof(m_keyBuffer));
        memset(m_outputBuffer, 0, sizeof(m_outputBuffer));
        m_statusMessage = "All fields cleared";
        m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
    }

    void SaveToFile() {
        try {
            if (m_outputBuffer[0] == '\0') throw std::runtime_error("No output data to save");
            std::ofstream file(m_filenameBuffer, std::ios::binary);
            if (!file.is_open()) throw std::runtime_error("Cannot open file for writing");
            file.write(m_outputBuffer, strlen(m_outputBuffer));
            file.close();
            m_statusMessage = "File saved successfully: " + std::string(m_filenameBuffer);
            m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
        }
        catch (const std::exception& e) {
            m_statusMessage = "Save error: " + std::string(e.what());
            m_statusColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    void LoadFromFile() {
        try {
            std::ifstream file(m_filenameBuffer, std::ios::binary);
            if (!file.is_open()) throw std::runtime_error("Cannot open file for reading");

            file.seekg(0, std::ios::end);
            size_t fileSize = static_cast<size_t>(file.tellg());
            file.seekg(0, std::ios::beg);

            if (fileSize >= INPUT_BUFFER_SIZE) {
                throw std::runtime_error("File too large (max " + std::to_string(INPUT_BUFFER_SIZE - 1) + " bytes)");
            }

            std::memset(m_inputBuffer, 0, INPUT_BUFFER_SIZE);
            file.read(m_inputBuffer, fileSize);
            m_inputBuffer[fileSize] = '\0';
            file.close();

            m_statusMessage = "File loaded successfully: " + std::string(m_filenameBuffer);
            m_statusColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
        }
        catch (const std::exception& e) {
            m_statusMessage = "Load error: " + std::string(e.what());
            m_statusColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }
};

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        createDeviceFlags, featureLevelArray, 2,
        D3D11_SDK_VERSION, &sd, &g_pSwapChain,
        &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (hr == DXGI_ERROR_UNSUPPORTED)
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
            createDeviceFlags, featureLevelArray, 2,
            D3D11_SDK_VERSION, &sd, &g_pSwapChain,
            &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (hr != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer = nullptr;
    HRESULT hr = g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (SUCCEEDED(hr) && pBackBuffer != nullptr)
    {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    case WM_DPICHANGED:
    {
        const RECT* suggested_rect = (RECT*)lParam;
        ::SetWindowPos(hWnd, nullptr, suggested_rect->left, suggested_rect->top,
            suggested_rect->right - suggested_rect->left,
            suggested_rect->bottom - suggested_rect->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
    break;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);

}

static void LoadSystemFonts() {
    ImGuiIO& io = ImGui::GetIO();
    const char* segoeUIPath = "C:/Windows/Fonts/segoeui.ttf";
    std::ifstream segoeTest(segoeUIPath);
    if (segoeTest.good()) {
        io.Fonts->AddFontFromFileTTF(segoeUIPath, 16.0f);
        segoeTest.close();
    }
    else {
        io.Fonts->AddFontDefault();
    }
    io.Fonts->Build();
}

int main(int, char**)
{
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L,
                       GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr,
                       L"Modern Encryption Tool", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Modern Encryption Tool - ImGui + DirectX11",
        WS_OVERLAPPEDWINDOW, 100, 100, 900, 700,
        nullptr, nullptr, wc.hInstance, nullptr);

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    LoadSystemFonts();
    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    EncryptionApp app;

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        app.Render();

        ImGui::Render();
        const float clear_color_with_alpha[4] = { 0.45f, 0.55f, 0.60f, 1.00f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_pSwapChain->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}