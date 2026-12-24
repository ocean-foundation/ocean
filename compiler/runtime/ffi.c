/* C variadic calls whose argument count is known only at run time (array or
 * ...any expansion). Linked only into programs that need it; requires libffi. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ffi.h>

typedef struct OcType OcType;
typedef struct { const char *name; const OcType *type; int64_t offset, bitOffset, bits, valueParam, unitSize, exported; } OcField;
struct OcType {
    int64_t kind, size, align, bits, flags;
    const OcType *elem, *key;
    const char *name;
    int64_t nfields; const OcField *fields;
};
typedef struct { const OcType *t; void *data; } OcAny;
typedef struct OcArr { int64_t len, cap; char *data; } OcArr;
enum { K_INT = 1, K_FLOAT, K_BOOL, K_STRING, K_PTR, K_DYN, K_ARRAY, K_BUFFER, K_MAP, K_STRUCT, K_ENUM, K_IFACE, K_FUNC, K_BUFLIST };
enum { F_SIGNED = 1, F_NAMED = 16, F_UNION = 32, F_CFUNC = 64, F_BFLOAT = 128, F_ABI = 256 };
/* slot kinds: 1 i32, 2 i64, 3 double, 4 float, 5 pointer, 6 i8, 7 i16, 8 u8, 9 u16, 10 u32, 11 struct (by address), 0 void */
static ffi_type *slot_type(int64_t k) {
    switch (k) {
    case 1: return &ffi_type_sint32;
    case 2: return &ffi_type_sint64;
    case 3: return &ffi_type_double;
    case 4: return &ffi_type_float;
    case 5: return &ffi_type_pointer;
    case 6: return &ffi_type_sint8;
    case 7: return &ffi_type_sint16;
    case 8: return &ffi_type_uint8;
    case 9: return &ffi_type_uint16;
    case 10: return &ffi_type_uint32;
    }
    return &ffi_type_void;
}
extern const char *oc_str_cdata(const void *s);
extern int64_t oc_str_len(const void *s);
extern void oc_panic_c(const char *why);
static void *ffi_calloc(size_t count, size_t sz) {
    size_t tot;
    if (__builtin_mul_overflow(count, sz, &tot)) __builtin_trap();
    void *p = calloc(1, tot ? tot : 1);
    if (!p) __builtin_trap();
    return p;
}

/* ---- struct types ----
 * A struct passes as libffi passes a C struct of the same members. libffi
 * lays members out naturally, so a struct whose fields are elsewhere (pack,
 * align(n), blank padding off the natural offsets) cannot pass this way. */
typedef struct { void **items; size_t n, cap; } Pool;
static void *pool_alloc(Pool *p, size_t count, size_t sz) {
    if (p->n == p->cap) {
        size_t cap = p->cap ? p->cap * 2 : 8;
        void **items = realloc(p->items, cap * sizeof(void *));
        if (!items) __builtin_trap();
        p->items = items; p->cap = cap;
    }
    void *m = ffi_calloc(count, sz);
    p->items[p->n++] = m;
    return m;
}
static void pool_free(Pool *p) {
    for (size_t i = 0; i < p->n; i++) free(p->items[i]);
    free(p->items);
}
static _Noreturn void bad_struct(Pool *p, const char *why) {
    pool_free(p);
    oc_panic_c(why);
    __builtin_trap();
}
static ffi_type *member_type(const OcType *t, Pool *pool, int depth);
/* add appends t's members (an array's elements one by one) at their natural
 * offsets, checking them against the descriptor's offset. */
static void add_member(const OcType *t, int64_t offset, ffi_type ***elems, size_t *n, size_t *cap, int64_t *off, int64_t *align, Pool *pool, int depth) {
    if (t->kind == K_BUFFER && t->bits > 0) {
        for (int64_t i = 0; i < t->bits; i++) add_member(t->elem, offset + i * t->elem->size, elems, n, cap, off, align, pool, depth + 1);
        return;
    }
    ffi_type *m = member_type(t, pool, depth + 1);
    int64_t a = t->align > 0 ? t->align : 1;
    int64_t at = (*off + a - 1) / a * a;
    if (at != offset) bad_struct(pool, "a struct with packed, aligned or padded fields cannot be passed through a run-time variadic expansion; pass a pointer");
    *off = at + t->size;
    if (a > *align) *align = a;
    if (*n + 1 >= *cap) {
        size_t nc = *cap * 2;
        ffi_type **grown = pool_alloc(pool, nc, sizeof(ffi_type *));
        memcpy(grown, *elems, *n * sizeof(ffi_type *));
        *elems = grown; *cap = nc;
    }
    (*elems)[(*n)++] = m;
}
static ffi_type *struct_type(const OcType *t, Pool *pool, int depth) {
    if (depth > 64) bad_struct(pool, "a struct nests too deeply to be passed through a run-time variadic expansion");
    if (t->flags & F_UNION) bad_struct(pool, "a union cannot be passed through a run-time variadic expansion; pass a pointer");
    if (t->flags & F_ABI) bad_struct(pool, "a struct with @abi cannot be passed through a run-time variadic expansion; pass a pointer");
    if (t->nfields == 0) bad_struct(pool, "an empty struct cannot be passed through a run-time variadic expansion");
    size_t cap = 8, n = 0;
    ffi_type **elems = pool_alloc(pool, cap, sizeof(ffi_type *));
    int64_t off = 0, align = 1;
    for (int64_t i = 0; i < t->nfields; i++) {
        const OcField *f = &t->fields[i];
        if (f->bits || f->valueParam) bad_struct(pool, "a struct with bitfields or value parameters cannot be passed as a C variadic argument; pass a pointer");
        add_member(f->type, f->offset, &elems, &n, &cap, &off, &align, pool, depth);
    }
    /* libffi lays the struct out from its members: their extent and their
       alignment must be the struct's own, or align(n) would be lost */
    if ((off + align - 1) / align * align != t->size || t->align != align) bad_struct(pool, "a struct with packed, aligned or padded fields cannot be passed through a run-time variadic expansion; pass a pointer");
    elems[n] = NULL;
    ffi_type *st = pool_alloc(pool, 1, sizeof(ffi_type));
    st->type = FFI_TYPE_STRUCT;
    st->elements = elems;
    return st;
}
static ffi_type *member_type(const OcType *t, Pool *pool, int depth) {
    switch (t->kind) {
    case K_INT:
        switch (t->bits) {
        case 8: return (t->flags & F_SIGNED) ? &ffi_type_sint8 : &ffi_type_uint8;
        case 16: return (t->flags & F_SIGNED) ? &ffi_type_sint16 : &ffi_type_uint16;
        case 32: return (t->flags & F_SIGNED) ? &ffi_type_sint32 : &ffi_type_uint32;
        case 64: return (t->flags & F_SIGNED) ? &ffi_type_sint64 : &ffi_type_uint64;
        }
        break;
    case K_BOOL: return &ffi_type_uint8;
    case K_FLOAT:
        if (t->bits == 16) bad_struct(pool, "a struct with f16 or bf16 fields cannot be passed through a run-time variadic expansion (libffi has no 16-bit floats)");
        if (t->bits == 80 || t->bits == 128) bad_struct(pool, "a struct with f80 or f128 fields cannot be passed through a run-time variadic expansion; pass a pointer");
        return t->bits == 32 ? &ffi_type_float : &ffi_type_double;
    case K_PTR: return &ffi_type_pointer;
    case K_BUFFER: if (t->bits <= 0) return &ffi_type_pointer; break;
    case K_STRUCT: return struct_type(t, pool, depth);
    }
    bad_struct(pool, "a struct field has no C equivalent, so the struct cannot be passed as a C variadic argument; pass a pointer");
}

static void store_slot(int64_t kind, uint64_t raw, uint64_t *dst) {
    *dst = 0;
    if (kind == 4) {
        uint32_t bits = (uint32_t)raw;
        float fv;
        memcpy(&fv, &bits, 4);
        memcpy(dst, &fv, sizeof(fv));
    } else if (kind == 1) {
        int32_t iv = (int32_t)raw;
        memcpy(dst, &iv, sizeof(iv));
    } else if (kind == 6) {
        int8_t iv = (int8_t)raw;
        memcpy(dst, &iv, sizeof(iv));
    } else if (kind == 7) {
        int16_t iv = (int16_t)raw;
        memcpy(dst, &iv, sizeof(iv));
    } else if (kind == 8) {
        uint8_t uv = (uint8_t)raw;
        memcpy(dst, &uv, sizeof(uv));
    } else if (kind == 9) {
        uint16_t uv = (uint16_t)raw;
        memcpy(dst, &uv, sizeof(uv));
    } else if (kind == 10) {
        uint32_t uv = (uint32_t)raw;
        memcpy(dst, &uv, sizeof(uv));
    } else if (kind == 5 || kind == 11) {
        void *p = (void *)(uintptr_t)raw;
        memcpy(dst, &p, sizeof(p));
    } else {
        *dst = raw;
    }
}
/* Classify a boxed value with C default argument promotions. */
/* A value it rejects frees the call's pool (its arrays too) before panicking,
   so a recovered panic leaks nothing. */
static void promote(const OcAny *a, int64_t *kind, uint64_t *value, Pool *pool) {
    const OcType *t = a->t;
    *kind = 2; *value = 0;
    if (!t) { *kind = 5; return; }
    if (t->kind == K_BUFFER && t->bits <= 0) {
        *kind = 5;
        store_slot(5, (uint64_t)(uintptr_t)a->data, value);
        return;
    }
    if (!a->data) { *kind = 5; return; }
    if (t->kind == K_STRUCT) {
        /* passed as the C struct it boxes (§11.6) */
        *kind = 11;
        store_slot(11, (uint64_t)(uintptr_t)a->data, value);
        return;
    }
    if (t->kind == K_INT && t->bits > 64) {
        /* SPEC 11.6: C interop takes integers wider than 64 bits only as 128-bit parameters */
        bad_struct(pool, "an integer wider than 64 bits cannot be passed as a C variadic argument; narrow it with ->");
    }
    if (t->kind == K_INT || t->kind == K_BOOL) {
        int64_t bits = t->kind == K_BOOL ? 1 : t->bits;
        uint64_t raw = 0;
        size_t sz = (t->size > 0 && t->size < 8) ? (size_t)t->size : (t->size >= 8 ? 8 : 0);
        if (sz) memcpy(&raw, a->data, sz);
        if (bits < 64) raw &= ((uint64_t)1 << bits) - 1;
        int sign = (t->flags & 1) && bits < 64 && ((raw >> (bits - 1)) & 1);
        if (sign) raw |= ~(((uint64_t)1 << bits) - 1);
        *kind = (t->kind == K_INT && !(t->flags & 1) && bits == 32) ? 10 : (bits <= 32 ? 1 : 2);
        store_slot(*kind, raw, value);
        return;
    }
    if (t->kind == K_FLOAT) {
        if (t->bits == 16) bad_struct(pool, "an f16 or bf16 value cannot be passed through a run-time variadic expansion (libffi has no 16-bit floats)");
        if (t->bits == 80 || t->bits == 128) bad_struct(pool, "an f80 or f128 value cannot be passed through a run-time variadic expansion");
        double d = t->bits == 32 ? *(const float *)a->data : *(const double *)a->data;
        memcpy(value, &d, 8); *kind = 3; return;
    }
    if (t->kind == K_STRING) {
        *kind = 5;
        size_t n = oc_str_len(a->data);
        char *copy = pool_alloc(pool, n + 1, 1);
        memcpy(copy, oc_str_cdata(a->data), n);
        store_slot(5, (uint64_t)(uintptr_t)copy, value);
        return;
    }
    /* what the checker accepts statically (§11.6): an Ocean closure, array,
     * map, enum or interface has no C form, and its box is not C data */
    if (t->kind != K_PTR && t->kind != K_BUFFER)
        bad_struct(pool, "a value with no C equivalent (a closure, array, map, enum or interface) cannot be a C variadic argument");
    if (t->kind == K_BUFFER && t->bits > 0 && (t->flags & F_NAMED))
        bad_struct(pool, "a defined type over a fixed buffer cannot be a C variadic argument; cast to the underlying buffer type or pass a pointer instead");
    *kind = 5;
    if (t->kind == K_PTR) {
        size_t sz = (t->size > 0 && t->size < 8) ? (size_t)t->size : (t->size >= 8 ? 8 : 0);
        if (sz) memcpy(value, a->data, sz);
    } else {
        store_slot(5, (uint64_t)(uintptr_t)a->data, value);
    }
}
/* fn: target; ret: slot kind of the result; n fixed+explicit slots in kinds/values,
 * nfixed of them declared; extras: dynamic array of OcAny appended. A struct
 * slot (kind 11) holds the struct's address and descs[i] its type; a struct
 * result (ret 11) of type rdesc is stored at rslot. */
uint64_t oc_cvar_call(void *fn, int64_t ret, int64_t nfixed, int64_t n, const int64_t *kinds, const uint64_t *values, OcArr *extras,
                      const OcType *const *descs, const OcType *rdesc, void *rslot) {
    if (n < 0 || nfixed < 0) __builtin_trap();
    int64_t nextra = extras ? extras->len : 0;
    if (nextra < 0) __builtin_trap();
    int64_t total;
    if (__builtin_add_overflow(n, nextra, &total) || total < 0 || (uint64_t)total > (SIZE_MAX / sizeof(uint64_t)) - 1) __builtin_trap();
    size_t cap = (size_t)total + 1;
    /* from the pool, which a rejected argument frees before it panics */
    Pool pool = {0};
    ffi_type **types = pool_alloc(&pool, cap, sizeof(*types));
    void **args = pool_alloc(&pool, cap, sizeof(*args));
    uint64_t *store = pool_alloc(&pool, cap, sizeof(*store));
    int64_t *k = pool_alloc(&pool, cap, sizeof(*k));
    for (int64_t i = 0; i < n; i++) { k[i] = kinds[i]; store_slot(k[i], values[i], &store[i]); }
    for (int64_t i = 0; i < nextra; i++) promote(&((OcAny *)extras->data)[i], &k[n + i], &store[n + i], &pool);
    for (int64_t i = 0; i < total; i++) {
        if (k[i] == 11) {
            const OcType *st = i < n ? descs[i] : ((OcAny *)extras->data)[i - n].t;
            types[i] = struct_type(st, &pool, 0);
            args[i] = (void *)(uintptr_t)store[i];   /* the struct's own storage */
        } else {
            types[i] = slot_type(k[i]);
            args[i] = &store[i];
        }
    }
    ffi_type *rtype = ret == 11 ? struct_type(rdesc, &pool, 0) : slot_type(ret);
    ffi_cif cif;
    if (ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, (unsigned)nfixed, (unsigned)total, rtype, types) != FFI_OK) abort();
    uint64_t out = 0;
    if (ret == 11) {
        /* libffi may store whole registers: give it room, then copy the struct */
        size_t room = rtype->size < 32 ? 32 : rtype->size;
        void *tmp = ffi_calloc(1, room);
        ffi_call(&cif, FFI_FN(fn), tmp, args);
        memcpy(rslot, tmp, (size_t)rdesc->size);
        free(tmp);
    } else if (ret == 3) {
        double dres = 0.0;
        ffi_call(&cif, FFI_FN(fn), &dres, args);
        memcpy(&out, &dres, 8);
    } else if (ret == 4) {
        float fres = 0.0f;
        ffi_call(&cif, FFI_FN(fn), &fres, args);
        uint32_t bits = 0;
        memcpy(&bits, &fres, 4);
        out = (uint64_t)bits;
    } else if (ret == 5) {
        void *pres = NULL;
        ffi_call(&cif, FFI_FN(fn), &pres, args);
        out = (uint64_t)(uintptr_t)pres;
    } else {
        ffi_arg ares = 0;
        ffi_call(&cif, FFI_FN(fn), ret ? (void *)&ares : NULL, args);
        if (ret == 6) out = (uint64_t)(int64_t)(int8_t)ares;
        else if (ret == 7) out = (uint64_t)(int64_t)(int16_t)ares;
        else if (ret == 1) out = (uint64_t)(int64_t)(int32_t)ares;
        else if (ret == 8) out = (uint64_t)(uint8_t)ares;
        else if (ret == 9) out = (uint64_t)(uint16_t)ares;
        else if (ret == 10) out = (uint64_t)(uint32_t)ares;
        else out = (uint64_t)ares;
    }
    pool_free(&pool);   /* types, args, store and k with it */
    return out;
}
