#pragma once

void MockMvCamera_Reset();
int  MockMvCamera_OpenCount();
int  MockMvCamera_StartGrabbingCount();
int  MockMvCamera_FrameCount();

void MockMvCamera_SetHasDevice(bool v);
void MockMvCamera_SetGrabReturn(int rc);
