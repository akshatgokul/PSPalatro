#pragma once
#define GU_DIRECT 0
#define GU_COLOR_BUFFER_BIT 1
#define GU_SCISSOR_TEST 1
#define GU_TEXTURE_2D 2
#define GU_BLEND 3
#define GU_CW 0
#define GU_SMOOTH 0
#define GU_ADD 0
#define GU_SRC_ALPHA 0
#define GU_ONE_MINUS_SRC_ALPHA 0
#define GU_PROJECTION 0
#define GU_VIEW 1
#define GU_MODEL 2
static inline void sceGuStart(int a, void *b) {}
static inline void sceGuFinish(void) {}
static inline int sceGuSync(int a, int b) { return 0; }
static inline void sceGuClearColor(unsigned c) {}
static inline void sceGuClear(int f) {}
static inline void *sceGuSwapBuffers(void) { return 0; }
static inline void sceGuOffset(int a, int b) {}
static inline void sceGuViewport(int a, int b, int c, int d) {}
static inline void sceGuScissor(int a, int b, int c, int d) {}
static inline void sceGuEnable(int a) {}
static inline void sceGuDisable(int a) {}
static inline void sceGuFrontFace(int a) {}
static inline void sceGuShadeModel(int a) {}
static inline void sceGuBlendFunc(int a, int b, int c, int d, int e) {}
