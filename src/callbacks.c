#include "global.h"

static volatile int exitRequest = 0;

// Save request: raised by the callback thread, served by the main thread (the callbacks never touch g_game_state).
static volatile int saveRequested = 0;

void callbacks_request_save(void)
{
	saveRequested = 1;
}

int callbacks_save_requested(void)
{
	return saveRequested;
}

void callbacks_save_finished(void)
{
	saveRequested = 0;
}

int running()
{
	return !exitRequest;
}

int exitCallback(int arg1, int arg2, void *common)
{
	exitRequest = 1;
	callbacks_request_save();		// HOME quit: the main loop writes one last snapshot before it exits
	return 0;
}

// One suspend fires POWER_SWITCH then SUSPENDING: once a request was served, skip the rest until resume.
static volatile int suspendServed = 0;

// Suspend / power switch: ask for a snapshot and give the main thread a moment to write it (it keeps running frames).
int powerCallback(int unknown, int powerInfo, void *common)
{
	if (powerInfo & PSP_POWER_CB_RESUME_COMPLETE) suspendServed = 0;
	if ((powerInfo & (PSP_POWER_CB_POWER_SWITCH | PSP_POWER_CB_SUSPENDING | PSP_POWER_CB_STANDBY)) && !suspendServed)
	{
		callbacks_request_save();
		for (int waited = 0; saveRequested && waited < 80; waited++) sceKernelDelayThread(10 * 1000);	// <= 800 ms
		if (!saveRequested) suspendServed = 1;
		else if (!exitRequest) saveRequested = 0;	// timed out (busy scoring): do not save late after resume; the next event retries
	}
	return 0;
}

int callbackThread(SceSize args, void *argp)
{
	int cbid;

	cbid = sceKernelCreateCallback("Exit Callback", exitCallback, NULL);
	sceKernelRegisterExitCallback(cbid);

	cbid = sceKernelCreateCallback("Power Callback", powerCallback, NULL);
	scePowerRegisterCallback(0, cbid);

	sceKernelSleepThreadCB();

	return 0;
}

void setup_callbacks()
{
    int thid = 0;

	thid = sceKernelCreateThread("update_thread", callbackThread, 0x11, 0xFA0, 0, 0);
	if(thid >= 0)
	{
		sceKernelStartThread(thid, 0, 0);
	}
}