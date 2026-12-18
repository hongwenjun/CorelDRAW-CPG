#ifndef CDRAPI_H_INCLUDED
#define CDRAPI_H_INCLUDED

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <string.h>
#include <algorithm>
#include <cstdio>
#include <map>
#include <vector>
#include <iostream>
#include <fstream>
#include <chrono>
#include <math.h>
#include "WinData.h"

#import "VGCoreAuto.tlb" \
rename("GetCommandLine", "VGGetCommandLine") \
rename("CopyFile", "VGCore") \
rename("FindWindow", "VGFindWindow")

#define corel VGCore::IVGApplication
using namespace VGCore;



void BeginOpt(corel *cdr);
void EndOpt(corel *cdr);


#endif // CDRAPI_H_INCLUDED
