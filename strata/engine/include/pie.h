#pragma once
#include <stdint.h>
/* Operate on whole 32-bit words. Xtensa PIE rounds addresses down to
   16 bytes, so keep the partial ends inside the worker's own range.
   Keep hardware loops out of other loops and QR state inside one asm. */
static __attribute__((noinline,unused)) void clear_words(uint32_t *p,unsigned count){
#if defined(S3R_PIE) && defined(__XTENSA__)
    while(count && ((uintptr_t)p&15u)){*p++=0;--count;}
    unsigned blocks=count>>2;
    if(blocks){
        __asm__ volatile(
           "ee.zero.q q0\n\t"
           "loopnez %1, 1f\n\t"
           "ee.vst.128.ip q0, %0, 16\n\t"
           "1:\n\t"
           : "+&a"(p) : "a"(blocks) : "memory");
        count&=3u;
    }
#endif
    while(count--)*p++=0;
}
static __attribute__((noinline)) void copy_words(uint32_t *restrict p,
                                 const uint32_t *restrict q,unsigned count){
#if defined(S3R_PIE) && defined(__XTENSA__)
    if(!(((uintptr_t)p^(uintptr_t)q)&15u)){
        while(count && ((uintptr_t)p&15u)){*p++=*q++;--count;}
        unsigned blocks=count>>2;
        if(blocks){
            __asm__ volatile(
               "loopnez %2, 1f\n\t"
               "ee.vld.128.ip q0, %1, 16\n\t"
               "ee.vst.128.ip q0, %0, 16\n\t"
               "1:\n\t"
               : "+&a"(p), "+&a"(q) : "a"(blocks) : "memory");
            count&=3u;
        }
    }
#endif
    while(count--)*p++=*q++;
}
