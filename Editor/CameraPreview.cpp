#include "Editor.h"
#include "../Modules/Scene.h"
#include "../Modules/Log.h"
#include "../Core/Components/CameraComponent.h"
#include <imgui.h>

bool Editor::Target::Resize(int width, int height) {
    if (width == targetWidth && height == targetHeight && framebuffer) return true;
    if (!framebuffer) {
        glGenFramebuffers(1, &framebuffer);
        glGenTextures(1, &colorTexture);
        glGenRenderbuffers(1, &depthBuffer);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glBindTexture(GL_TEXTURE_2D, colorTexture);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);
    const bool valid = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (!valid) {
        LOG("Scene framebuffer is incomplete");
        return false;
    }
    targetWidth = width;
    targetHeight = height;
    return true;
}

void Editor::Target::Release() {
    glDeleteRenderbuffers(1, &depthBuffer);
    glDeleteTextures(1, &colorTexture);
    glDeleteFramebuffers(1, &framebuffer);
    depthBuffer = colorTexture = framebuffer = 0;
}

void Editor::CameraPreview(Scene& scene, const CameraComponent& lens,
    float aspect, float x, float y) {
    glBindFramebuffer(GL_FRAMEBUFFER, preview.framebuffer);
    glViewport(0, 0, preview.targetWidth, preview.targetHeight);
    scene.RenderScene(lens.View(), lens.Projection(aspect), aspect, true, &lens);

    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 top(x, y), bottom(x + preview.targetWidth, y + preview.targetHeight);
    draw->AddImage(static_cast<ImTextureID>(preview.colorTexture), top, bottom, {0, 1}, {1, 0});
    draw->AddRect(top, bottom, ImGui::GetColorU32(ImGuiCol_CheckMark));
    const auto name = scene.GetSelection()->GetName().c_str();
    const float height = ImGui::GetTextLineHeight() + 6;
    draw->PushClipRect(top, bottom, true);
    draw->AddRectFilled(top, {bottom.x, y + height}, IM_COL32(10, 17, 26, 210));
    draw->AddText({x + 7, y + 3}, ImGui::GetColorU32(ImGuiCol_Text), name);
    draw->PopClipRect();
}
