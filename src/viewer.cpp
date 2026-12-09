#include "viewer.h"

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

namespace {

constexpr int kPanelWidth = 340;  // width of the ImGui panel on the right, in window units

// Full-screen triangle made from the vertex number, so no vertex buffer is needed.
// Vertices (-1,-1), (3,-1), (-1,3) cover the whole viewport.
const char* kVertexShader = R"(#version 330 core
out vec2 uv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);  // (0,0), (2,0), (0,2)
    uv = vec2(p.x, 1.0 - p.y);  // image row 0 is the top of the screen
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

const char* kFragmentShader = R"(#version 330 core
in vec2 uv;
out vec4 frag_color;
uniform sampler2D image;
void main() { frag_color = vec4(texture(image, uv).rgb, 1.0); }
)";

GLuint compile(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Shader error: %s\n", log);
    }
    return shader;
}

GLuint make_program() {
    GLuint vs = compile(GL_VERTEX_SHADER, kVertexShader);
    GLuint fs = compile(GL_FRAGMENT_SHADER, kFragmentShader);
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

// Grey image of the light visibility: white = fully lit, black = umbra,
// grey = penumbra, dark blue = no diffuse surface (sky, mirror, glass).
Image visibility_image(const Renderer& r) {
    const RenderSettings& s = r.settings();
    Image img(s.width, s.height);
    std::vector<float> vis = r.visibility();
    for (std::size_t i = 0; i < vis.size(); ++i)
        img.pixels[i] = vis[i] < 0 ? Vec3{0.02f, 0.02f, 0.08f} : Vec3{vis[i], vis[i], vis[i]};
    return img;
}

}  // namespace

int run_viewer(Scene& scene, Camera& camera, RenderSettings settings) {
    if (!glfwInit()) {
        std::fprintf(stderr, "Could not initialise GLFW\n");
        return 1;
    }
    // OpenGL 3.3 core profile (forward compatible is required on macOS).
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    GLFWwindow* window = glfwCreateWindow(settings.width + kPanelWidth, std::max(settings.height, 560),
                                          "CG_03 Distributed Ray Tracing - Team 15", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Could not open an OpenGL 3.3 window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);  // vsync
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::fprintf(stderr, "Could not initialise GLEW\n");
        return 1;
    }
    glGetError();  // glewInit can leave a harmless GL_INVALID_ENUM behind

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // do not write imgui.ini
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    GLuint program = make_program();
    GLuint vao;  // the core profile needs a vertex array object bound to draw
    glGenVertexArrays(1, &vao);
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // rows of RGB bytes are not 4-byte aligned

    // UI state.
    const int kCounts[] = {1, 4, 16, 64, 256, 1024, 4096};
    const char* kCountNames[] = {"1", "4", "16", "64", "256", "1024", "4096"};
    int count_index = 3;
    for (int i = 0; i < 7; ++i)
        if (kCounts[i] == settings.samples) count_index = i;
    settings.samples = kCounts[count_index];
    int sampler = settings.sampler == Sampler::Random ? 0 : 1;
    bool dof = camera.aperture > 0;
    float aperture = dof ? camera.aperture : 0.15f;
    bool show_visibility = false;
    std::string message;

    Renderer renderer;
    renderer.reset(settings);
    double render_seconds = 0;
    bool dirty = true;  // texture needs uploading

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);

        // Add samples for up to ~25 ms per frame, so the window stays responsive.
        if (!renderer.finished()) {
            auto start = std::chrono::steady_clock::now();
            double elapsed = 0;
            do {
                renderer.add_samples(scene, camera, 1);
                elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            } while (!renderer.finished() && elapsed < 0.025);
            render_seconds += elapsed;
            dirty = true;
        }
        if (dirty) {
            Image shown = show_visibility ? visibility_image(renderer) : renderer.image();
            std::vector<std::uint8_t> bytes = to_rgb8(shown);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, shown.width, shown.height, 0, GL_RGB,
                         GL_UNSIGNED_BYTE, bytes.data());
            dirty = false;
        }

        // ImGui panel. Any change restarts the accumulation from zero samples.
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        int win_w, win_h;
        glfwGetWindowSize(window, &win_w, &win_h);
        ImGui::SetNextWindowPos(ImVec2(float(win_w - kPanelWidth), 0));
        ImGui::SetNextWindowSize(ImVec2(float(kPanelWidth), float(win_h)));
        ImGui::Begin("Controls", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
        bool changed = false;

        ImGui::Text("Samples: %d / %d per pixel", renderer.samples_done(), settings.samples);
        ImGui::Text("Render time: %.2f s", render_seconds);
        ImGui::Separator();

        ImGui::Text("Sampling");
        changed |= ImGui::RadioButton("Random", &sampler, 0);
        ImGui::SameLine();
        changed |= ImGui::RadioButton("Stratified", &sampler, 1);
        changed |= ImGui::Combo("Samples (N)", &count_index, kCountNames, 7);
        ImGui::Separator();

        ImGui::Text("Area light (0 x 0 = point light)");
        changed |= ImGui::SliderFloat("Width", &scene.light.width, 0.0f, 6.0f, "%.2f");
        changed |= ImGui::SliderFloat("Depth", &scene.light.depth, 0.0f, 6.0f, "%.2f");
        ImGui::Separator();

        changed |= ImGui::Checkbox("Depth of field", &dof);
        changed |= ImGui::SliderFloat("Aperture", &aperture, 0.01f, 0.5f, "%.2f");
        changed |= ImGui::SliderFloat("Focus distance", &camera.focus_distance, 2.0f, 12.0f, "%.2f");
        ImGui::Separator();

        changed |= ImGui::SliderInt("Max bounces", &settings.max_depth, 0, 8);
        if (ImGui::Checkbox("Show light visibility", &show_visibility)) dirty = true;
        ImGui::Separator();

        if (ImGui::Button("Restart")) changed = true;
        ImGui::SameLine();
        if (ImGui::Button("Save PNG")) {
            std::string name = "render_" + std::to_string(renderer.samples_done()) + "spp.png";
            message = save_png(renderer.image(), name) ? "Saved " + name : "Could not save " + name;
        }
        if (!message.empty()) ImGui::TextWrapped("%s", message.c_str());
        ImGui::Separator();
        ImGui::TextWrapped("Grey in 'Show light visibility' = penumbra: only part of the light is "
                           "visible from that point.");
        ImGui::End();

        if (changed) {
            settings.sampler = sampler == 0 ? Sampler::Random : Sampler::Stratified;
            settings.samples = kCounts[count_index];
            camera.aperture = dof ? aperture : 0.0f;
            renderer.reset(settings);
            render_seconds = 0;
            dirty = true;
        }

        // Draw the image in the area left of the panel, keeping its aspect ratio.
        int fb_w, fb_h;
        glfwGetFramebufferSize(window, &fb_w, &fb_h);
        float scale = float(fb_w) / float(win_w);  // 2 on Retina screens
        int area_w = int(float(win_w - kPanelWidth) * scale);
        float aspect = float(settings.width) / float(settings.height);
        int view_w = area_w, view_h = int(float(area_w) / aspect);
        if (view_h > fb_h) {
            view_h = fb_h;
            view_w = int(float(fb_h) * aspect);
        }
        glViewport(0, 0, fb_w, fb_h);
        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glViewport((area_w - view_w) / 2, (fb_h - view_h) / 2, view_w, view_h);
        glUseProgram(program);
        glBindVertexArray(vao);
        glBindTexture(GL_TEXTURE_2D, texture);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    glDeleteTextures(1, &texture);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
