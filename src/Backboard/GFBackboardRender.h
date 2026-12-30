#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GSUIGFBackboardRoute {
    uint32_t slot;
    bool isDark;
} GSUIGFBackboardRoute;

typedef struct GSUIGFBackboardRenderLayout {
    ptrdiff_t filterAtomOffset;
    ptrdiff_t sourceTextureOffset;
    ptrdiff_t destinationTextureOffset;
    ptrdiff_t contextDestinationOffset;
    ptrdiff_t commandBufferOffset;
} GSUIGFBackboardRenderLayout;

typedef void (*GSUIGFGaussianRender13Fn)(
    void *self, void *filter, uintptr_t opaque2, void *context, float opacity,
    void *sourceSurface, float scale, uintptr_t flags,
    uintptr_t opaque6, uintptr_t opaque7, uintptr_t opaque8);

typedef void (*GSUIGFGaussianRender14Fn)(
    void *self, void *filter, uintptr_t opaque2, void *context, float opacity,
    void *sourceSurface, float scale, double opaqueD2,
    uintptr_t opaque5, uintptr_t opaque6, uintptr_t opaque7);

typedef void (*GSUIGFBackboardStopEncodersFn)(void *context);
typedef bool (*GSUIGFBackboardLookupRouteFn)(uint32_t atom, GSUIGFBackboardRoute *outRoute);

typedef struct GSUIGFBackboardRenderBindings {
    GSUIGFBackboardRenderLayout layout;
    GSUIGFGaussianRender13Fn previousRender13;
    GSUIGFGaussianRender14Fn previousRender14;
    GSUIGFBackboardStopEncodersFn stopEncoders;
    GSUIGFBackboardLookupRouteFn lookupRoute;
} GSUIGFBackboardRenderBindings;

GSUIGFBackboardRenderLayout GSUIGFBackboardLayoutForOS(unsigned major, ptrdiff_t commandBufferOffset);
bool GSUIGFBackboardRenderConfigure(const GSUIGFBackboardRenderBindings *bindings);
void GSUIGFBackboardRender13(void *self, void *filter, uintptr_t opaque2, void *context,
                         float opacity, void *sourceSurface, float scale, uintptr_t flags,
                         uintptr_t opaque6, uintptr_t opaque7, uintptr_t opaque8, GSUIGFBackboardRoute route);
void GSUIGFBackboardRender14(void *self, void *filter, uintptr_t opaque2, void *context,
                         float opacity, void *sourceSurface, float scale, double opaqueD2,
                         uintptr_t opaque5, uintptr_t opaque6, uintptr_t opaque7, GSUIGFBackboardRoute route);
void GSUIGFBackboardRenderUIGlass13(void *self, void *filter, uintptr_t opaque2, void *context,
                                float opacity, void *sourceSurface, float scale, uintptr_t flags,
                                uintptr_t opaque6, uintptr_t opaque7, uintptr_t opaque8, GSUIGFBackboardRoute route);
void GSUIGFBackboardRenderUIGlass14(void *self, void *filter, uintptr_t opaque2, void *context,
                                float opacity, void *sourceSurface, float scale, double opaqueD2,
                                uintptr_t opaque5, uintptr_t opaque6, uintptr_t opaque7, GSUIGFBackboardRoute route);
void GSUIGFBackboardRenderShutdown(void);

#ifdef __cplusplus
}
#endif
