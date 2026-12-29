/*
 * Minimal non-GPU SDL3 helper & camera (H4) stubs for linking abyssport's
 * runtime on PS4 without porting SDL3's video/camera/platform backends.
 */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/platform/platform.h"

/* ---------------------------------------------------------------- core helpers */

const char *SDL_GetError(void) {
    return "";
}

void SDL_free(void *mem) {
    free(mem);
}

Uint64 SDL_GetTicksNS(void) {
    return plat_now_us() * 1000ull;
}

char *SDL_GetPrefPath(const char *org, const char *app) {
    (void)org; (void)app;
    const char *dir = "/data/uncharted-ps4/";
    size_t len = strlen(dir) + 1u;
    char *out = (char *)malloc(len);
    if (out) memcpy(out, dir, len);
    return out;
}

/* ---------------------------------------------------------------- properties */

SDL_PropertiesID SDL_CreateProperties(void) { return 1u; }
void SDL_DestroyProperties(SDL_PropertiesID props) { (void)props; }
bool SDL_SetBooleanProperty(SDL_PropertiesID props, const char *name, bool value) {
    (void)props; (void)name; (void)value; return true;
}
bool SDL_SetPointerProperty(SDL_PropertiesID props, const char *name, void *value) {
    (void)props; (void)name; (void)value; return true;
}
bool SDL_SetStringProperty(SDL_PropertiesID props, const char *name, const char *value) {
    (void)props; (void)name; (void)value; return true;
}
const char *SDL_GetStringProperty(SDL_PropertiesID props, const char *name,
                                  const char *default_value) {
    (void)props;
    if (name && strcmp(name, SDL_PROP_GPU_DEVICE_NAME_STRING) == 0)
        return "AMD Liverpool (PS4 RADV)";
    if (name && strcmp(name, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING) == 0)
        return "Mesa 26.0.8 (ps4-kit)";
    if (name && strcmp(name, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING) == 0)
        return "RADV gfx7/CI";
    return default_value;
}

/* ---------------------------------------------------------------- H4 camera stubs */

bool SDL_InitSubSystem(SDL_InitFlags flags) { (void)flags; return false; }
SDL_InitFlags SDL_WasInit(SDL_InitFlags flags) { (void)flags; return 0; }
SDL_CameraID *SDL_GetCameras(int *count) { if (count) *count = 0; return NULL; }
SDL_Camera *SDL_OpenCamera(SDL_CameraID instance_id, const SDL_CameraSpec *spec) {
    (void)instance_id; (void)spec; return NULL;
}
SDL_Surface *SDL_AcquireCameraFrame(SDL_Camera *camera, Uint64 *timestampNS) {
    (void)camera; (void)timestampNS; return NULL;
}
void SDL_ReleaseCameraFrame(SDL_Camera *camera, SDL_Surface *frame) {
    (void)camera; (void)frame;
}

/* ---------------------------------------------------------------- surface / png stubs */

SDL_Surface *SDL_CreateSurfaceFrom(int width, int height, SDL_PixelFormat format,
                                   void *pixels, int pitch) {
    (void)width; (void)height; (void)format; (void)pixels; (void)pitch;
    return NULL;
}
SDL_Surface *SDL_ConvertSurface(SDL_Surface *surface, SDL_PixelFormat format) {
    (void)surface; (void)format; return NULL;
}
SDL_Surface *SDL_DuplicateSurface(SDL_Surface *surface) {
    (void)surface; return NULL;
}
SDL_Surface *SDL_ScaleSurface(SDL_Surface *surface, int width, int height,
                              SDL_ScaleMode scaleMode) {
    (void)surface; (void)width; (void)height; (void)scaleMode;
    return NULL;
}
void SDL_DestroySurface(SDL_Surface *surface) { (void)surface; }
bool SDL_SavePNG(SDL_Surface *surface, const char *file) {
    (void)surface; (void)file; return false;
}
void SDL_Log(const char *fmt, ...) { (void)fmt; }
