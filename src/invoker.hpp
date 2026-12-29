#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <orbis/libkernel.h>

namespace rage {

inline uintptr_t g_eboot_base = 0;

// استخراج عنوان القاعدة الفعلي لملف eboot.bin داخل الذاكرة (مع ASLR)
inline bool resolve_eboot_base() {
    OrbisKernelModuleInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (sceKernelGetModuleInfo(0, &info) != 0) return false;
    if (info.segmentCount == 0) return false;
    g_eboot_base = reinterpret_cast<uintptr_t>(info.segmentInfo[0].address);
    return g_eboot_base != 0;
}

struct script_vec3 {
    float x; uint32_t _pad_x;
    float y; uint32_t _pad_y;
    float z; uint32_t _pad_z;
};

struct vec4f { float x, y, z, w; };

// التخطيط الدقيق لـ RAGE scrNativeCallContext ABI على PS4 x86-64
class scrNativeCallContext {
protected:
    void*        m_return_data;        // +0x00
    uint32_t     m_argument_count;     // +0x08
    void*        m_argument_data;      // +0x10
    uint32_t     m_data_count;         // +0x18
    script_vec3* m_script_vectors[4];  // +0x20
    vec4f        m_result_vectors[4];  // +0x40

public:
    void set_vector_results() {
        static_assert(offsetof(scrNativeCallContext, m_data_count) == 24, "ABI offset mismatch");
        static_assert(offsetof(scrNativeCallContext, m_script_vectors) == 32, "ABI offset mismatch");
        static_assert(offsetof(scrNativeCallContext, m_result_vectors) == 64, "ABI offset mismatch");

        uint32_t n = m_data_count;
        if (n > 4) n = 4;
        for (uint32_t i = 0; i < n; ++i) {
            if (!m_script_vectors[i]) continue;
            m_script_vectors[i]->x = m_result_vectors[i].x;
            m_script_vectors[i]->y = m_result_vectors[i].y;
            m_script_vectors[i]->z = m_result_vectors[i].z;
        }
        m_data_count = 0;
    }
};

class native_setup : public scrNativeCallContext {
private:
    uint8_t m_buffer[256];

public:
    native_setup() {
        m_return_data    = m_buffer;
        m_argument_data  = m_buffer;
        m_argument_count = 0;
        m_data_count     = 0;
        memset(m_script_vectors, 0, sizeof(m_script_vectors));
        memset(m_result_vectors, 0, sizeof(m_result_vectors));
        memset(m_buffer, 0, sizeof(m_buffer));
    }

    template <typename T>
    void push(T value) {
        if (m_argument_count >= 31) return;
        memset(&m_buffer[8 * m_argument_count], 0, 8);
        *reinterpret_cast<T*>(&m_buffer[8 * m_argument_count]) = value;
        m_argument_count++;
    }

    template <typename R>
    R get_return() const {
        return *reinterpret_cast<const R*>(m_buffer);
    }
};

template <>
inline void native_setup::get_return<void>() const {}

typedef void (*native_fn_t)(scrNativeCallContext*);

template <typename R, typename... Args>
inline R invoke_rva(uint64_t rva, Args... args) {
    native_setup ctx;
    int dummy[] = { 0, ((ctx.push(args)), 0)... };
    (void)dummy;

    if (!g_eboot_base) {
        if constexpr (!__is_same(R, void)) return R{};
        else return;
    }

    auto fn = reinterpret_cast<native_fn_t>(g_eboot_base + rva);
    fn(&ctx);
    ctx.set_vector_results();

    if constexpr (!__is_same(R, void)) {
        return ctx.get_return<R>();
    }
}

} // namespace rage
