#pragma once
namespace nch {

/*
 * A portable srand()/rand(): bit-identical to glibc's (TYPE_3) on every platform, so a seed draws the same numbers
 * on Linux, Windows and anywhere else - unlike std::srand()/std::rand(), whose generator each C library picks for
 * itself. The state is thread_local: a thread's sequence is never disturbed by draws on another, and each thread
 * starts as if seeded with 1, like the C library.
 */

//Equivalent to glibc's srand(seed). Seed 0 is seeded as 1.
void srand(unsigned seed);
//Equivalent to glibc's rand(): [0, 2^31-1].
int rand();

};
