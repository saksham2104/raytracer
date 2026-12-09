#pragma once

#include "camera.h"
#include "renderer.h"
#include "scene.h"

// Opens the live OpenGL window. Every frame adds samples to the image, so the
// noise fades while you watch; the ImGui panel changes the parameters and
// restarts the accumulation. Returns 0 when the window is closed.
int run_viewer(Scene& scene, Camera& camera, RenderSettings settings);
