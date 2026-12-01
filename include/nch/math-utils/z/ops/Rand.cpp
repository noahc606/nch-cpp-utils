#include "Rand.h"
#include <cstdint>
using namespace nch;

//glibc's TYPE_3 additive feedback generator: r[i] = r[i-31] + r[i-3] (mod 2^32), output with the low bit dropped.
struct GlibcRandState {
    static constexpr int DEGREE = 31;
    static constexpr int SEPARATION = 3;
    static constexpr int DISCARD = 310;

    uint32_t ring[DEGREE] = {};
    int front = SEPARATION;
    int rear = 0;

    GlibcRandState() { seed(1); }

    void seed(unsigned s) {
        //srandom_r: a Park-Miller LCG (16807 mod 2^31-1, by Schrage's method so it can't overflow) fills the
        //register, then the first 310 outputs are thrown away.
        if(s==0) s = 1;
        int32_t word = (int32_t)s;
        ring[0] = (uint32_t)word;
        for(int i = 1; i<DEGREE; i++) {
            int32_t hi = word/127773;
            int32_t lo = word%127773;
            word = 16807*lo-2836*hi;
            if(word<0) word += 2147483647;
            ring[i] = (uint32_t)word;
        }
        front = SEPARATION;
        rear = 0;
        for(int i = 0; i<DISCARD; i++) next();
    }

    int next() {
        ring[front] += ring[rear];
        int ret = (int)(ring[front]>>1);
        front = (front+1)%DEGREE;
        rear = (rear+1)%DEGREE;
        return ret;
    }
};

static thread_local GlibcRandState glibcRandState;

void nch::srand(unsigned seed) { glibcRandState.seed(seed); }
int nch::rand() { return glibcRandState.next(); }
