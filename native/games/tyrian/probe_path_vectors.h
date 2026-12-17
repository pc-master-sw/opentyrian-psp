#ifndef NATIVE_TYRIAN_PROBE_PATH_VECTORS_H
#define NATIVE_TYRIAN_PROBE_PATH_VECTORS_H
#include "probe_path.h"
enum { NATIVE_PATH_VECTOR_COUNT=8192 };
#define NATIVE_PATH_SIGNATURE 725261038u
typedef void (*NativePathShipStep)(NativePathShip *,int,int);
typedef bool (*NativePathShotStep)(NativePathShot *,int,int);
uint32_t native_path_signature_with(NativePathShipStep ship,NativePathShotStep shot);
uint32_t native_path_signature(void);
#endif
