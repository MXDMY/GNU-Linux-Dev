
#ifndef M_ATOMIC_H
#define M_ATOMIC_H

#ifdef __cplusplus
extern "C" {
#endif

// ========== 实现层探测 ==========

// 1. C11 <stdatomic.h>（先排除 MSVC）
#if ! defined(_MSC_VER) && defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L) && ! defined(__STDC_NO_ATOMICS__)
    // GCC 5 之前不提供 <stdatomic.h>，只看 __STDC_VERSION__ 会误判
    #if defined(__GNUC__) && ! defined(__clang__) && (__GNUC__ < 5)
        // 跳过本层
    // Clang 可能定义了 __STDC_VERSION__ >= 201112L 但未开启 _Atomic 特性
    #elif defined(__clang__)
        #if __has_feature(c_atomic) || __has_extension(c_atomic)
            #include <stdatomic.h>
            #define M_ATOMIC_LEVEL_C11
        #endif
        // 未开启 _Atomic 特性，跳过本层
    #else
        #include <stdatomic.h>
        #define M_ATOMIC_LEVEL_C11
    #endif
#endif

// 2. GCC/Clang __atomic_*（GCC 4.7 起提供）
#if ! defined(M_ATOMIC_LEVEL_C11)
    #if defined(__clang__) || (defined(__GNUC__) && (__GNUC__ > 4 || (__GNUC__ == 4 && __GNUC_MINOR__ >= 7)))
        #define M_ATOMIC_LEVEL_GNU_ATOMIC
    #endif
#endif

// 3. GCC __sync_*（GCC 4.1 起提供，仅在拿不到 __atomic 时兜底）
#if ! defined(M_ATOMIC_LEVEL_C11) && ! defined(M_ATOMIC_LEVEL_GNU_ATOMIC)
    #if defined(__GNUC__) && ! defined(__clang__) && (__GNUC__ > 4 || (__GNUC__ == 4 && __GNUC_MINOR__ >= 1))
        #define M_ATOMIC_LEVEL_GNU_SYNC
    #endif
#endif

// 4. MSVC <stdatomic.h>：需要 /std:c11（或更高）并开启 /experimental:c11atomics，
//    后者无法用宏探测；若编译失败，定义 M_ATOMIC_NO_MSVC_C11 跳过本层
#if ! defined(M_ATOMIC_LEVEL_C11) && ! defined(M_ATOMIC_LEVEL_GNU_ATOMIC) && ! defined(M_ATOMIC_LEVEL_GNU_SYNC)
    #if defined(_MSC_VER) && ! defined(M_ATOMIC_NO_MSVC_C11) && (_MSC_VER >= 1935) && \
        defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
        #include <stdatomic.h>
        #define M_ATOMIC_LEVEL_MSVC_C11
    #endif
#endif

// 5. MSVC _Interlocked*（VS2022 17.5 以前的版本）
#if ! defined(M_ATOMIC_LEVEL_C11) && ! defined(M_ATOMIC_LEVEL_GNU_ATOMIC) && \
    ! defined(M_ATOMIC_LEVEL_GNU_SYNC) && ! defined(M_ATOMIC_LEVEL_MSVC_C11)
    #if defined(_MSC_VER)
        #include <intrin.h>
        #define M_ATOMIC_LEVEL_MSVC_INTERLOCKED
    #endif
#endif

// ========== 统一接口 ==========
// 探测不到实现层时，本节不定义任何接口。

#if defined(M_ATOMIC_LEVEL_C11) || defined(M_ATOMIC_LEVEL_GNU_ATOMIC) || \
    defined(M_ATOMIC_LEVEL_GNU_SYNC) || defined(M_ATOMIC_LEVEL_MSVC_C11) || \
    defined(M_ATOMIC_LEVEL_MSVC_INTERLOCKED)
    // 原子变量声明辅助：C11 层要求变量本身是原子类型
    #if defined(M_ATOMIC_LEVEL_C11) || defined(M_ATOMIC_LEVEL_MSVC_C11)
        #define m_atomic_type(type) _Atomic(type)
    #else
        #define m_atomic_type(type) type
    #endif

    #if defined(M_ATOMIC_LEVEL_C11)
        /*
         * C11 标准库直接映射。
         * @param p 原子变量地址，底层会显式转成 _Atomic 指针
         * @param v 新值或运算数
         * @param expected 期望值地址，必须是普通（非原子）类型，失败时被写回观测值
         * @return load、fetch_add、fetch_sub、exchange 返回旧值；store 无返回值；
         *         compare_exchange 成功返回非 0，失败返回 0
         * @note 普通变量也能直接使用；这里用 __typeof__ 取得元素类型
         * @note C11 层要求 expected 指向非原子类型，且与 p 指向的类型一致
        */
        #if defined(__GNUC__) || defined(__clang__)
            #define m_atomic_load(p)             atomic_load((_Atomic __typeof__((void)0, *(p))*)(p))
            #define m_atomic_store(p, v)         atomic_store((_Atomic __typeof__((void)0, *(p))*)(p), (v))
            #define m_atomic_fetch_add(p, v)     atomic_fetch_add((_Atomic __typeof__((void)0, *(p))*)(p), (v))
            #define m_atomic_fetch_sub(p, v)     atomic_fetch_sub((_Atomic __typeof__((void)0, *(p))*)(p), (v))
            #define m_atomic_exchange(p, v)      atomic_exchange((_Atomic __typeof__((void)0, *(p))*)(p), (v))
            #define m_atomic_compare_exchange(p, expected, desired) \
                    atomic_compare_exchange_strong((_Atomic __typeof__((void)0, *(p))*)(p), (expected), (desired))
        #else
            // 其它 C11 编译器没有 __typeof__，变量需用 m_atomic_type 声明
            #define m_atomic_load(p)             atomic_load((p))
            #define m_atomic_store(p, v)         atomic_store((p), (v))
            #define m_atomic_fetch_add(p, v)     atomic_fetch_add((p), (v))
            #define m_atomic_fetch_sub(p, v)     atomic_fetch_sub((p), (v))
            #define m_atomic_exchange(p, v)      atomic_exchange((p), (v))
            #define m_atomic_compare_exchange(p, expected, desired) \
                    atomic_compare_exchange_strong((p), (expected), (desired))
        #endif
    #elif defined(M_ATOMIC_LEVEL_MSVC_C11)
        /*
         * MSVC 的 C11 层，同样是标准库映射。
         * @note 没有 __typeof__，变量必须用 m_atomic_type 声明
*/
        #define m_atomic_load(p)             atomic_load((p))
        #define m_atomic_store(p, v)         atomic_store((p), (v))
        #define m_atomic_fetch_add(p, v)     atomic_fetch_add((p), (v))
        #define m_atomic_fetch_sub(p, v)     atomic_fetch_sub((p), (v))
        #define m_atomic_exchange(p, v)      atomic_exchange((p), (v))
        #define m_atomic_compare_exchange(p, expected, desired) \
                atomic_compare_exchange_strong((p), (expected), (desired))
    #elif defined(M_ATOMIC_LEVEL_GNU_ATOMIC)
        /*
         * GCC/Clang 内建函数，__ATOMIC_SEQ_CST 与其它层保持一致。
         * @note 只支持整型与指针；compare_exchange 的 weak 参数固定为 0
*/
        #define m_atomic_load(p)             __atomic_load_n((p), __ATOMIC_SEQ_CST)
        #define m_atomic_store(p, v)         __atomic_store_n((p), (v), __ATOMIC_SEQ_CST)
        #define m_atomic_fetch_add(p, v)     __atomic_fetch_add((p), (v), __ATOMIC_SEQ_CST)
        #define m_atomic_fetch_sub(p, v)     __atomic_fetch_sub((p), (v), __ATOMIC_SEQ_CST)
        #define m_atomic_exchange(p, v)      __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
        #define m_atomic_compare_exchange(p, expected, desired) \
                __atomic_compare_exchange_n((p), (expected), (desired), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)
    #elif defined(M_ATOMIC_LEVEL_GNU_SYNC)
        // __sync 无纯 load/store，本层不提供 load/store 接口
        #define m_atomic_fetch_add(p, v)     __sync_fetch_and_add((p), (v))
        #define m_atomic_fetch_sub(p, v)     __sync_fetch_and_sub((p), (v))
        #define m_atomic_exchange(p, v)      __sync_lock_test_and_set((p), (v))
        #define m_atomic_compare_exchange(p, expected, desired) \
                __sync_bool_compare_and_swap((p), *(expected), (desired))
    #elif defined(M_ATOMIC_LEVEL_MSVC_INTERLOCKED)
        /*
         * MSVC 内建函数（VS2022 17.5 以前）。
         * @param p 4 字节变量地址，其它宽度会在编译期报错
         * @param expected 期望值地址，失败时被写回观测值
         * @return 与其它层一致
         * @note load 用 _InterlockedOr 实现，是 locked 读改写，要求目标内存可写；
         *       本层只支持 4 字节 long，指针与 64 位整型请改用其它实现层
*/
        #define M_ATOMIC_MSVC_SIZE_(p) \
                ((void)sizeof(char[1 - 2 * (int)(sizeof(*(p)) != sizeof(long))]))

        static __inline long m_atomic_msvc_load_(volatile long* p)
        {
            return _InterlockedOr(p, 0);
        }

        static __inline void m_atomic_msvc_store_(volatile long* p, long v)
        {
            (void)_InterlockedExchange(p, v);
        }

        static __inline long m_atomic_msvc_fetch_add_(volatile long* p, long v)
        {
            return _InterlockedExchangeAdd(p, v);
        }

        static __inline long m_atomic_msvc_fetch_sub_(volatile long* p, long v)
        {
            // 用无符号减法规避 -LONG_MIN 的有符号溢出
            return _InterlockedExchangeAdd(p, (long)(0UL - (unsigned long)v));
        }

        static __inline long m_atomic_msvc_exchange_(volatile long* p, long v)
        {
            return _InterlockedExchange(p, v);
        }

        static __inline int m_atomic_msvc_cas_(volatile long* p, long* expected, long desired)
        {
            long exp = *expected;
            long prev = _InterlockedCompareExchange(p, desired, exp);

            if (prev == exp)
                return 1;

            *expected = prev;
            return 0;
        }

        #define m_atomic_load(p) \
                (M_ATOMIC_MSVC_SIZE_(p), m_atomic_msvc_load_((volatile long*)(p)))
        #define m_atomic_store(p, v) \
                (M_ATOMIC_MSVC_SIZE_(p), m_atomic_msvc_store_((volatile long*)(p), (long)(v)))
        #define m_atomic_fetch_add(p, v) \
                (M_ATOMIC_MSVC_SIZE_(p), m_atomic_msvc_fetch_add_((volatile long*)(p), (long)(v)))
        #define m_atomic_fetch_sub(p, v) \
                (M_ATOMIC_MSVC_SIZE_(p), m_atomic_msvc_fetch_sub_((volatile long*)(p), (long)(v)))
        #define m_atomic_exchange(p, v) \
                (M_ATOMIC_MSVC_SIZE_(p), m_atomic_msvc_exchange_((volatile long*)(p), (long)(v)))
        #define m_atomic_compare_exchange(p, expected, desired) \
                (M_ATOMIC_MSVC_SIZE_(p), m_atomic_msvc_cas_((volatile long*)(p), (long*)(expected), (long)(desired)))
    #endif
#endif

#ifdef __cplusplus
}
#endif

#endif

