#pragma once

void MockMvCamera_Reset();
int  MockMvCamera_OpenCount();
int  MockMvCamera_StartGrabbingCount();
int  MockMvCamera_FrameCount();

void MockMvCamera_SetHasDevice(bool v);
void MockMvCamera_SetGrabReturn(int rc);
void MockMvCamera_RecordLastInt(const char* key, unsigned int value);
unsigned int MockMvCamera_LastInt(const char* key);
void MockMvCamera_SetLastInt(const char* key, unsigned int value);
