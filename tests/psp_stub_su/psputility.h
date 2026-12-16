#pragma once
// Host fake of the PSP Saved Data Utility: the test (tests/test_save_utility.c) implements the sce* calls
// with an in-memory "memory stick" so the real src/save_utility.c runs unchanged.
#include <stdlib.h>
#define memalign(a, s) malloc(s)
#define PSP_SYSTEMPARAM_LANGUAGE_ENGLISH 1
#define PSP_UTILITY_ACCEPT_CROSS 1
#define PSP_SYSTEMPARAM_ID_INT_LANGUAGE 1
#define PSP_SYSTEMPARAM_ID_INT_UNKNOWN 2
#define PSP_UTILITY_SAVEDATA_AUTOLOAD 0
#define PSP_UTILITY_SAVEDATA_AUTOSAVE 1
#define PSP_UTILITY_SAVEDATA_LISTLOAD 2
#define PSP_UTILITY_SAVEDATA_LISTSAVE 3
#define PSP_UTILITY_SAVEDATA_FOCUS_LATEST 1
#define PSP_UTILITY_SAVEDATA_FOCUS_FIRSTEMPTY 2
#define PSP_UTILITY_DIALOG_NONE 0
#define PSP_UTILITY_DIALOG_INIT 1
#define PSP_UTILITY_DIALOG_VISIBLE 2
#define PSP_UTILITY_DIALOG_QUIT 3
#define PSP_UTILITY_DIALOG_FINISHED 4
typedef struct { int size, language, buttonSwap, graphicsThread, accessThread, fontThread, soundThread; int result; } SceUtilityBase;
typedef struct { void *buf; unsigned bufSize; unsigned size; } SceUtilityFile;
typedef struct { char title[128], savedataTitle[128], detail[1024]; int parentalLevel; } SceUtilitySfo;
typedef struct { SceUtilityFile icon0; char *title; } PspUtilitySavedataListSaveNewData;
typedef struct
{
    SceUtilityBase base;
    int mode, overwrite, focus;
    char key[32], gameName[16], saveName[32], fileName[16];
    char (*saveNameList)[20];
    void *dataBuf; unsigned dataBufSize, dataSize;
    SceUtilitySfo sfoParam;
    SceUtilityFile icon0FileData, pic1FileData;
    PspUtilitySavedataListSaveNewData *newData;
} SceUtilitySavedataParam;
int sceUtilityGetSystemParamInt(int id, int *value);
int sceUtilitySavedataInitStart(SceUtilitySavedataParam *p);
int sceUtilitySavedataGetStatus(void);
int sceUtilitySavedataUpdate(int n);
int sceUtilitySavedataShutdownStart(void);
