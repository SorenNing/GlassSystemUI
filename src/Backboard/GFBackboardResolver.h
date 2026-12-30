#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t (*GSUIGFInternAtomFn)(const char *name);
typedef void (*GSUIGFAddFilterFn)(uint32_t atom, const void *descriptor);
typedef void (*GSUIGFStopEncodersFn)(void *context);

typedef struct GSUIGFBackboardResolvedSymbols {
    GSUIGFInternAtomFn internAtom;
    GSUIGFAddFilterFn addFilter;
    GSUIGFStopEncodersFn stopEncoders;
    const void *gaussianDescriptor;
    const uintptr_t *gaussianVtable;
    const uintptr_t *filterTableSlot;
    int renderSlot;
    int edgeInfoSlot;
    ptrdiff_t commandBufferOffset;
} GSUIGFBackboardResolvedSymbols;

uintptr_t GSUIGFBackboardStripCode(uintptr_t p);
uintptr_t GSUIGFBackboardStripData(uintptr_t p);
void *GSUIGFBackboardMakeCallable(uintptr_t p);
bool GSUIGFBackboardResolveSymbols(GSUIGFBackboardResolvedSymbols *out, unsigned osMajor);
const char *GSUIGFBackboardResolverLastError(void);

#ifdef __cplusplus
}
#endif
