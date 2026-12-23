#ifndef SHIM_KERNEL_H
#define SHIM_KERNEL_H
struct DIRENTRY { char name[20]; int attr, size; struct DIRENTRY *next; int head; char system[4]; };
#endif
