/*
 * dtbo_patcher.c — Zero-dependency C DTBO / FDT parser & patcher for NX789J (RM692H5).
 *
 * Modes:
 *   dtbo_patcher --inspect <dtbo.img>
 *   dtbo_patcher <input.img> <output.img> --mode <165|185|200>
 *
 * Scans all DTBO entries for bf237 RM692H5 dev0/dev1 panel nodes containing
 * qcom,mdss-dsi-display-timings, injects FE40/FED4 overclock timings (165Hz,
 * optionally +185Hz or +185/+200Hz) cloned from stock timing@3, adds FE40/FED4 restore
 * sequences to timing@0..3 so lower modes revert cleanly, re-serializes and
 * re-validates every modified FDT in memory, and writes a partition-sized DTBO.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DTBO_MAGIC 0xD7B7AB1Eu
#define FDT_MAGIC  0xD00DFEEDu

#define FDT_BEGIN_NODE 1u
#define FDT_END_NODE   2u
#define FDT_PROP       3u
#define FDT_NOP        4u
#define FDT_END        9u

static const char *TARGET_PANELS[2] = {
    "qcom,mdss_dsi_bf237_rm692h5_6p8_dev0_dsc_cmd",
    "qcom,mdss_dsi_bf237_rm692h5_6p8_dev1_dsc_cmd",
};

/* PHY timings (14 bytes) */
static const uint8_t PHY_165[14] = {
    0x00, 0x28, 0x0a, 0x0b, 0x27, 0x26, 0x0a, 0x0b, 0x07, 0x02, 0x04, 0x00, 0x24, 0x1a
};
static const uint8_t PHY_185[14] = {
    0x00, 0x2b, 0x0c, 0x0c, 0x28, 0x26, 0x0c, 0x0c, 0x08, 0x02, 0x04, 0x00, 0x26, 0x1a
};
static const uint8_t PHY_200[14] = {
    0x00, 0x30, 0x0c, 0x0d, 0x2a, 0x27, 0x0d, 0x0d, 0x09, 0x02, 0x04, 0x00, 0x29, 0x1b
};

/* timing-switch-command anchors & payloads (9-byte DCS Long Write frames) */
static const uint8_t SW_TAIL_FE00[9] = {
    0x39, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xfe, 0x00
};

static const uint8_t RESTORE_PREFIX_SW[45] = {
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0xfe, 0xd4,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x14, 0x00,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x1c, 0x01,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x23, 0x05,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x24, 0xaf
};

static const uint8_t RESTORE_SUFFIX_SW[18] = {
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0xfe, 0x40,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x6f, 0x61
};

static const uint8_t OC_SW[90] = {
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0xfe, 0x40,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x6f, 0x48,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0xfe, 0xd4,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x14, 0x00,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x1c, 0x00,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x21, 0x03,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x22, 0xe0,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x23, 0x03,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x24, 0xe2,
    0x39, 0x00, 0x00, 0x40, 0x00, 0x00, 0x02, 0x14, 0x83
};

/* on-command anchor & payload (9-byte DCS Short Write 1-param frames) */
static const uint8_t ON_ANCHOR_FE00[9] = {
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0xfe, 0x00
};

static const uint8_t OC_ON[90] = {
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0xfe, 0x40,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x6f, 0x48,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0xfe, 0xd4,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x14, 0x00,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x1c, 0x00,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x21, 0x03,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x22, 0xe0,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x23, 0x03,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x24, 0xe2,
    0x15, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x14, 0x83
};

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static void write_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8)  & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static size_t align4(size_t v) {
    return (v + 3u) & ~((size_t)3u);
}

static size_t align8(size_t v) {
    return (v + 7u) & ~((size_t)7u);
}

static void *xmalloc(size_t sz) {
    void *p = malloc(sz ? sz : 1u);
    if (!p) {
        fprintf(stderr, "ERROR: out of memory (%zu bytes)\n", sz);
        exit(2);
    }
    return p;
}

static void *xrealloc(void *ptr, size_t sz) {
    void *p = realloc(ptr, sz ? sz : 1u);
    if (!p) {
        fprintf(stderr, "ERROR: out of memory (%zu bytes)\n", sz);
        exit(2);
    }
    return p;
}

static char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1u;
    char *p = (char *)xmalloc(n);
    memcpy(p, s, n);
    return p;
}

/* Dynamic byte buffer */
typedef struct {
    uint8_t *data;
    size_t   len;
    size_t   cap;
} Buf;

static void buf_init(Buf *b, size_t init_cap) {
    b->cap = init_cap ? init_cap : 256u;
    b->data = (uint8_t *)xmalloc(b->cap);
    b->len = 0u;
}

static void buf_reserve(Buf *b, size_t extra) {
    if (b->len + extra <= b->cap) return;
    size_t ncap = b->cap ? b->cap : 256u;
    while (ncap < b->len + extra) {
        ncap *= 2u;
    }
    b->data = (uint8_t *)xrealloc(b->data, ncap);
    b->cap = ncap;
}

static void buf_append(Buf *b, const void *src, size_t n) {
    if (!n) return;
    buf_reserve(b, n);
    memcpy(b->data + b->len, src, n);
    b->len += n;
}

static void buf_append_be32(Buf *b, uint32_t v) {
    uint8_t tmp[4];
    write_be32(tmp, v);
    buf_append(b, tmp, 4u);
}

static void buf_append_zero(Buf *b, size_t n) {
    if (!n) return;
    buf_reserve(b, n);
    memset(b->data + b->len, 0, n);
    b->len += n;
}

static void buf_free(Buf *b) {
    free(b->data);
    b->data = NULL;
    b->len = b->cap = 0u;
}

/* FDT AST Structures */
typedef struct {
    char    *name;
    uint8_t *val;
    size_t   len;
} FdtProp;

typedef struct FdtNode {
    char            *name;
    FdtProp         *props;
    size_t           prop_cnt;
    size_t           prop_cap;
    struct FdtNode **children;
    size_t           child_cnt;
    size_t           child_cap;
} FdtNode;

typedef struct {
    uint32_t version;
    uint32_t last_comp_version;
    uint32_t boot_cpuid_phys;
    uint8_t *mem_rsv;
    size_t   mem_rsv_len;
    FdtNode *root;
} FdtDoc;

static FdtNode *node_new(const char *name) {
    FdtNode *n = (FdtNode *)xmalloc(sizeof(FdtNode));
    n->name = xstrdup(name);
    n->props = NULL;
    n->prop_cnt = n->prop_cap = 0u;
    n->children = NULL;
    n->child_cnt = n->child_cap = 0u;
    return n;
}

static void node_add_prop(FdtNode *n, const char *name, const uint8_t *val, size_t len) {
    if (n->prop_cnt == n->prop_cap) {
        n->prop_cap = n->prop_cap ? n->prop_cap * 2u : 8u;
        n->props = (FdtProp *)xrealloc(n->props, n->prop_cap * sizeof(FdtProp));
    }
    FdtProp *p = &n->props[n->prop_cnt++];
    p->name = xstrdup(name);
    p->len = len;
    p->val = len ? (uint8_t *)xmalloc(len) : NULL;
    if (len) memcpy(p->val, val, len);
}

static void node_add_child(FdtNode *parent, FdtNode *child) {
    if (parent->child_cnt == parent->child_cap) {
        parent->child_cap = parent->child_cap ? parent->child_cap * 2u : 4u;
        parent->children = (FdtNode **)xrealloc(parent->children, parent->child_cap * sizeof(FdtNode *));
    }
    parent->children[parent->child_cnt++] = child;
}

static FdtNode *node_find_child(FdtNode *n, const char *name) {
    for (size_t i = 0; i < n->child_cnt; i++) {
        if (strcmp(n->children[i]->name, name) == 0) {
            return n->children[i];
        }
    }
    return NULL;
}

static FdtProp *node_find_prop(FdtNode *n, const char *name) {
    for (size_t i = 0; i < n->prop_cnt; i++) {
        if (strcmp(n->props[i].name, name) == 0) {
            return &n->props[i];
        }
    }
    return NULL;
}

static void prop_set_bytes(FdtProp *p, const uint8_t *val, size_t len) {
    uint8_t *nv = len ? (uint8_t *)xmalloc(len) : NULL;
    if (len) memcpy(nv, val, len);
    free(p->val);
    p->val = nv;
    p->len = len;
}

static FdtNode *node_clone_shallow(const FdtNode *src, const char *new_name) {
    FdtNode *dst = node_new(new_name);
    for (size_t i = 0; i < src->prop_cnt; i++) {
        node_add_prop(dst, src->props[i].name, src->props[i].val, src->props[i].len);
    }
    return dst;
}

static void fdt_node_free(FdtNode *n) {
    if (!n) return;
    free(n->name);
    for (size_t i = 0; i < n->prop_cnt; i++) {
        free(n->props[i].name);
        free(n->props[i].val);
    }
    free(n->props);
    for (size_t i = 0; i < n->child_cnt; i++) {
        fdt_node_free(n->children[i]);
    }
    free(n->children);
    free(n);
}

static void fdt_doc_free(FdtDoc *doc) {
    if (!doc) return;
    free(doc->mem_rsv);
    fdt_node_free(doc->root);
    memset(doc, 0, sizeof(*doc));
}

static const char *get_str_safe(const uint8_t *strtab, size_t strtab_len, uint32_t off) {
    if (off >= strtab_len) return NULL;
    const void *z = memchr(strtab + off, '\0', strtab_len - off);
    if (!z) return NULL;
    return (const char *)(strtab + off);
}

static int parse_fdt(const uint8_t *blob, size_t sz, FdtDoc *out) {
    memset(out, 0, sizeof(*out));
    if (sz < 40u) {
        fprintf(stderr, "ERROR: FDT too small (%zu B)\n", sz);
        return -1;
    }
    uint32_t magic       = read_be32(blob + 0);
    uint32_t totalsize   = read_be32(blob + 4);
    uint32_t off_struct  = read_be32(blob + 8);
    uint32_t off_strings = read_be32(blob + 12);
    uint32_t off_mem     = read_be32(blob + 16);
    uint32_t version     = read_be32(blob + 20);
    uint32_t last_comp   = read_be32(blob + 24);
    uint32_t boot_cpu    = read_be32(blob + 28);
    uint32_t sz_strings  = read_be32(blob + 32);
    uint32_t sz_struct   = read_be32(blob + 36);

    if (magic != FDT_MAGIC || totalsize > sz ||
        off_mem < 40u || off_struct < off_mem ||
        (size_t)off_struct + sz_struct > totalsize ||
        (size_t)off_strings + sz_strings > totalsize) {
        fprintf(stderr, "ERROR: corrupt FDT header\n");
        return -1;
    }

    out->version = version;
    out->last_comp_version = last_comp;
    out->boot_cpuid_phys = boot_cpu;
    out->mem_rsv_len = off_struct - off_mem;
    out->mem_rsv = out->mem_rsv_len ? (uint8_t *)xmalloc(out->mem_rsv_len) : NULL;
    if (out->mem_rsv_len) memcpy(out->mem_rsv, blob + off_mem, out->mem_rsv_len);

    const uint8_t *strtab = blob + off_strings;
    size_t p = off_struct;
    size_t struct_end = (size_t)off_struct + sz_struct;

    FdtNode **stack = NULL;
    size_t depth = 0u, cap = 0u;
    int ended = 0;

    while (p + 4u <= struct_end) {
        uint32_t tok = read_be32(blob + p);
        p += 4u;
        if (tok == FDT_BEGIN_NODE) {
            const void *z = memchr(blob + p, '\0', struct_end - p);
            if (!z) {
                fprintf(stderr, "ERROR: unterminated node name in FDT\n");
                goto fail;
            }
            const char *nm = (const char *)(blob + p);
            size_t nlen = (size_t)((const uint8_t *)z - (blob + p)) + 1u;
            p = align4(p + nlen);
            if (p > struct_end) goto fail;

            FdtNode *n = node_new(nm);
            if (depth > 0u) {
                node_add_child(stack[depth - 1u], n);
            } else {
                if (out->root != NULL) {
                    fdt_node_free(n);
                    fprintf(stderr, "ERROR: multiple root nodes in FDT\n");
                    goto fail;
                }
                out->root = n;
            }
            if (depth == cap) {
                cap = cap ? cap * 2u : 16u;
                stack = (FdtNode **)xrealloc(stack, cap * sizeof(FdtNode *));
            }
            stack[depth++] = n;
        } else if (tok == FDT_END_NODE) {
            if (depth == 0u) {
                fprintf(stderr, "ERROR: unmatched FDT_END_NODE\n");
                goto fail;
            }
            depth--;
        } else if (tok == FDT_PROP) {
            if (depth == 0u || p + 8u > struct_end) goto fail;
            uint32_t ln = read_be32(blob + p);
            uint32_t no = read_be32(blob + p + 4u);
            p += 8u;
            if (ln > struct_end - p) goto fail;
            const char *pname = get_str_safe(strtab, sz_strings, no);
            if (!pname) {
                fprintf(stderr, "ERROR: invalid FDT string offset %u\n", no);
                goto fail;
            }
            node_add_prop(stack[depth - 1u], pname, blob + p, ln);
            p = align4(p + ln);
            if (p > struct_end) goto fail;
        } else if (tok == FDT_NOP) {
            continue;
        } else if (tok == FDT_END) {
            ended = 1;
            break;
        } else {
            fprintf(stderr, "ERROR: unknown FDT token %u\n", tok);
            goto fail;
        }
    }

    if (!ended || depth != 0u || out->root == NULL) {
        fprintf(stderr, "ERROR: incomplete FDT tree (ended=%d depth=%zu)\n", ended, depth);
        goto fail;
    }

    free(stack);
    return 0;

fail:
    free(stack);
    fdt_doc_free(out);
    return -1;
}

typedef struct {
    char   **names;
    uint32_t *offs;
    size_t   cnt;
    size_t   cap;
    Buf      buf;
} StrTabBuilder;

static void strtab_init(StrTabBuilder *sb) {
    sb->names = NULL;
    sb->offs = NULL;
    sb->cnt = sb->cap = 0u;
    buf_init(&sb->buf, 1024u);
}

static uint32_t strtab_intern(StrTabBuilder *sb, const char *s) {
    for (size_t i = 0; i < sb->cnt; i++) {
        if (strcmp(sb->names[i], s) == 0) return sb->offs[i];
    }
    if (sb->cnt == sb->cap) {
        sb->cap = sb->cap ? sb->cap * 2u : 64u;
        sb->names = (char **)xrealloc(sb->names, sb->cap * sizeof(char *));
        sb->offs  = (uint32_t *)xrealloc(sb->offs, sb->cap * sizeof(uint32_t));
    }
    uint32_t off = (uint32_t)sb->buf.len;
    sb->names[sb->cnt] = xstrdup(s);
    sb->offs[sb->cnt]  = off;
    sb->cnt++;
    buf_append(&sb->buf, s, strlen(s) + 1u);
    return off;
}

static void strtab_free(StrTabBuilder *sb) {
    for (size_t i = 0; i < sb->cnt; i++) free(sb->names[i]);
    free(sb->names);
    free(sb->offs);
    buf_free(&sb->buf);
}

static void emit_node(const FdtNode *n, Buf *st, StrTabBuilder *sb) {
    buf_append_be32(st, FDT_BEGIN_NODE);
    size_t nlen = strlen(n->name) + 1u;
    buf_append(st, n->name, nlen);
    buf_append_zero(st, align4(nlen) - nlen);

    for (size_t i = 0; i < n->prop_cnt; i++) {
        const FdtProp *p = &n->props[i];
        uint32_t no = strtab_intern(sb, p->name);
        buf_append_be32(st, FDT_PROP);
        buf_append_be32(st, (uint32_t)p->len);
        buf_append_be32(st, no);
        buf_append(st, p->val, p->len);
        buf_append_zero(st, align4(p->len) - p->len);
    }

    for (size_t i = 0; i < n->child_cnt; i++) {
        emit_node(n->children[i], st, sb);
    }

    buf_append_be32(st, FDT_END_NODE);
}

static int serialize_fdt(const FdtDoc *doc, uint8_t **out_blob, size_t *out_len) {
    Buf st;
    StrTabBuilder sb;
    buf_init(&st, 8192u);
    strtab_init(&sb);

    emit_node(doc->root, &st, &sb);
    buf_append_be32(&st, FDT_END);

    size_t off_mem = align8(40u);
    size_t hdr_pad = off_mem - 40u;
    size_t off_struct = off_mem + doc->mem_rsv_len;
    size_t off_strings = off_struct + st.len;
    size_t total = off_strings + sb.buf.len;

    uint8_t *blob = (uint8_t *)xmalloc(total);
    write_be32(blob + 0,  FDT_MAGIC);
    write_be32(blob + 4,  (uint32_t)total);
    write_be32(blob + 8,  (uint32_t)off_struct);
    write_be32(blob + 12, (uint32_t)off_strings);
    write_be32(blob + 16, (uint32_t)off_mem);
    write_be32(blob + 20, doc->version);
    write_be32(blob + 24, doc->last_comp_version);
    write_be32(blob + 28, doc->boot_cpuid_phys);
    write_be32(blob + 32, (uint32_t)sb.buf.len);
    write_be32(blob + 36, (uint32_t)st.len);
    if (hdr_pad) memset(blob + 40u, 0, hdr_pad);
    if (doc->mem_rsv_len) memcpy(blob + off_mem, doc->mem_rsv, doc->mem_rsv_len);
    memcpy(blob + off_struct, st.data, st.len);
    memcpy(blob + off_strings, sb.buf.data, sb.buf.len);

    buf_free(&st);
    strtab_free(&sb);

    /* Validate by re-parsing */
    FdtDoc check;
    if (parse_fdt(blob, total, &check) != 0) {
        free(blob);
        return -1;
    }
    fdt_doc_free(&check);

    *out_blob = blob;
    *out_len = total;
    return 0;
}

typedef struct {
    FdtNode **items;
    size_t    cnt;
    size_t    cap;
} NodeList;

static void walk_panel_timings(FdtNode *n, NodeList *out) {
    for (int i = 0; i < 2; i++) {
        if (strcmp(n->name, TARGET_PANELS[i]) == 0) {
            FdtNode *tn = node_find_child(n, "qcom,mdss-dsi-display-timings");
            if (tn != NULL) {
                if (out->cnt == out->cap) {
                    out->cap = out->cap ? out->cap * 2u : 4u;
                    out->items = (FdtNode **)xrealloc(out->items, out->cap * sizeof(FdtNode *));
                }
                out->items[out->cnt++] = tn;
            }
        }
    }
    for (size_t c = 0; c < n->child_cnt; c++) {
        walk_panel_timings(n->children[c], out);
    }
}

static int apply_sw_restore(FdtNode *timing_node) {
    FdtProp *p = node_find_prop(timing_node, "qcom,mdss-dsi-timing-switch-command");
    if (!p || p->len < sizeof(SW_TAIL_FE00)) {
        fprintf(stderr, "ERROR: missing or short timing-switch-command on %s\n", timing_node->name);
        return -1;
    }
    if (memcmp(p->val + p->len - sizeof(SW_TAIL_FE00), SW_TAIL_FE00, sizeof(SW_TAIL_FE00)) != 0) {
        fprintf(stderr, "ERROR: unexpected timing-switch-command tail on %s\n", timing_node->name);
        return -1;
    }
    size_t mid_len = p->len - sizeof(SW_TAIL_FE00);
    size_t new_len = sizeof(RESTORE_PREFIX_SW) + mid_len + sizeof(RESTORE_SUFFIX_SW) + sizeof(SW_TAIL_FE00);
    uint8_t *nv = (uint8_t *)xmalloc(new_len);
    size_t pos = 0u;
    memcpy(nv + pos, RESTORE_PREFIX_SW, sizeof(RESTORE_PREFIX_SW)); pos += sizeof(RESTORE_PREFIX_SW);
    memcpy(nv + pos, p->val, mid_len);                              pos += mid_len;
    memcpy(nv + pos, RESTORE_SUFFIX_SW, sizeof(RESTORE_SUFFIX_SW)); pos += sizeof(RESTORE_SUFFIX_SW);
    memcpy(nv + pos, SW_TAIL_FE00, sizeof(SW_TAIL_FE00));           pos += sizeof(SW_TAIL_FE00);
    free(p->val);
    p->val = nv;
    p->len = new_len;
    return 0;
}

static int apply_oc_cmds(FdtNode *timing_node) {
    FdtProp *sw = node_find_prop(timing_node, "qcom,mdss-dsi-timing-switch-command");
    if (!sw || sw->len < sizeof(SW_TAIL_FE00) ||
        memcmp(sw->val + sw->len - sizeof(SW_TAIL_FE00), SW_TAIL_FE00, sizeof(SW_TAIL_FE00)) != 0) {
        fprintf(stderr, "ERROR: unexpected timing-switch-command tail on %s\n", timing_node->name);
        return -1;
    }
    size_t prefix_len = sw->len - sizeof(SW_TAIL_FE00);
    size_t new_sw_len = prefix_len + sizeof(OC_SW) + sizeof(SW_TAIL_FE00);
    uint8_t *nsw = (uint8_t *)xmalloc(new_sw_len);
    memcpy(nsw, sw->val, prefix_len);
    memcpy(nsw + prefix_len, OC_SW, sizeof(OC_SW));
    memcpy(nsw + prefix_len + sizeof(OC_SW), SW_TAIL_FE00, sizeof(SW_TAIL_FE00));
    free(sw->val);
    sw->val = nsw;
    sw->len = new_sw_len;

    FdtProp *on = node_find_prop(timing_node, "qcom,mdss-dsi-on-command");
    if (!on || on->len < sizeof(ON_ANCHOR_FE00)) {
        fprintf(stderr, "ERROR: missing or short on-command on %s\n", timing_node->name);
        return -1;
    }
    /* Find LAST occurrence of 15 01 00 00 00 00 02 fe 00 */
    size_t anchor_pos = (size_t)-1;
    for (size_t i = on->len - sizeof(ON_ANCHOR_FE00) + 1u; i > 0u; i--) {
        size_t idx = i - 1u;
        if (memcmp(on->val + idx, ON_ANCHOR_FE00, sizeof(ON_ANCHOR_FE00)) == 0) {
            anchor_pos = idx;
            break;
        }
    }
    if (anchor_pos == (size_t)-1) {
        fprintf(stderr, "ERROR: could not locate FE00 anchor in on-command on %s\n", timing_node->name);
        return -1;
    }
    size_t new_on_len = on->len + sizeof(OC_ON);
    uint8_t *non = (uint8_t *)xmalloc(new_on_len);
    memcpy(non, on->val, anchor_pos);
    memcpy(non + anchor_pos, OC_ON, sizeof(OC_ON));
    memcpy(non + anchor_pos + sizeof(OC_ON), on->val + anchor_pos, on->len - anchor_pos);
    free(on->val);
    on->val = non;
    on->len = new_on_len;
    return 0;
}

static int set_u32_prop(FdtNode *n, const char *name, uint32_t v) {
    FdtProp *p = node_find_prop(n, name);
    if (!p || p->len != 4u) {
        fprintf(stderr, "ERROR: missing or non-u32 prop %s on %s\n", name, n->name);
        return -1;
    }
    uint8_t tmp[4];
    write_be32(tmp, v);
    prop_set_bytes(p, tmp, 4u);
    return 0;
}

static FdtNode *build_oc_timing(const FdtNode *stock_t3, const char *name,
                                uint32_t cell_idx, uint32_t fps,
                                uint32_t xfer_us, const uint8_t *phy14) {
    FdtNode *t = node_clone_shallow(stock_t3, name);
    if (set_u32_prop(t, "cell-index", cell_idx) != 0 ||
        set_u32_prop(t, "qcom,mdss-dsi-panel-framerate", fps) != 0 ||
        set_u32_prop(t, "qcom,mdss-mdp-transfer-time-us", xfer_us) != 0) {
        fdt_node_free(t);
        return NULL;
    }
    FdtProp *phy = node_find_prop(t, "qcom,mdss-dsi-panel-phy-timings");
    if (!phy || phy->len != 14u) {
        fprintf(stderr, "ERROR: missing or non-14B phy-timings on %s\n", name);
        fdt_node_free(t);
        return NULL;
    }
    prop_set_bytes(phy, phy14, 14u);
    if (apply_oc_cmds(t) != 0) {
        fdt_node_free(t);
        return NULL;
    }
    return t;
}

static uint8_t *read_entire_file(const char *path, size_t *out_sz) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "ERROR: cannot open '%s' for reading\n", path);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long lsz = ftell(fp);
    if (lsz < 32) {
        fprintf(stderr, "ERROR: invalid file size %ld for '%s'\n", lsz, path);
        fclose(fp);
        return NULL;
    }
    rewind(fp);
    size_t sz = (size_t)lsz;
    uint8_t *buf = (uint8_t *)xmalloc(sz);
    size_t rd = fread(buf, 1u, sz, fp);
    fclose(fp);
    if (rd != sz) {
        fprintf(stderr, "ERROR: short read on '%s' (%zu/%zu)\n", path, rd, sz);
        free(buf);
        return NULL;
    }
    *out_sz = sz;
    return buf;
}

static int inspect_dtbo(const uint8_t *buf, size_t sz) {
    if (sz < 32u || read_be32(buf) != DTBO_MAGIC) {
        fprintf(stderr, "ERROR: invalid DTBO magic\n");
        return 1;
    }
    uint32_t hdr_sz = read_be32(buf + 8);
    uint32_t esz    = read_be32(buf + 12);
    uint32_t ec     = read_be32(buf + 16);
    uint32_t eo     = read_be32(buf + 20);
    if (hdr_sz != 32u || esz < 32u || eo < 32u || (size_t)eo + (size_t)ec * esz > sz) {
        fprintf(stderr, "ERROR: invalid DTBO table bounds\n");
        return 1;
    }

    size_t bf237_entries = 0u;
    size_t panel_nodes = 0u;
    size_t min_timings = 9999u;
    size_t max_timings = 0u;

    for (uint32_t i = 0; i < ec; i++) {
        const uint8_t *ent = buf + eo + (size_t)i * esz;
        uint32_t dt_sz  = read_be32(ent + 0);
        uint32_t dt_off = read_be32(ent + 4);
        if ((size_t)dt_off + dt_sz > sz) {
            fprintf(stderr, "ERROR: entry %u out of bounds\n", i);
            return 1;
        }
        FdtDoc doc;
        if (parse_fdt(buf + dt_off, dt_sz, &doc) != 0) return 1;
        NodeList nl = { NULL, 0u, 0u };
        walk_panel_timings(doc.root, &nl);
        if (nl.cnt > 0u) bf237_entries++;
        for (size_t k = 0; k < nl.cnt; k++) {
            panel_nodes++;
            size_t tc = nl.items[k]->child_cnt;
            if (tc < min_timings) min_timings = tc;
            if (tc > max_timings) max_timings = tc;
        }
        free(nl.items);
        fdt_doc_free(&doc);
    }

    const char *status = "UNSUPPORTED";
    if (bf237_entries > 0u) {
        if (min_timings == 4u && max_timings == 4u) status = "STOCK";
        else if (max_timings >= 5u) status = "PATCHED";
    } else {
        min_timings = 0u;
    }

    printf("entries=%u bf237_entries=%zu panel_nodes=%zu min_timings=%zu max_timings=%zu status=%s\n",
           ec, bf237_entries, panel_nodes, min_timings, max_timings, status);
    return (bf237_entries > 0u) ? 0 : 2;
}

static int patch_dtbo(const char *in_path, const char *out_path, int target_mode) {
    size_t in_sz = 0u;
    uint8_t *in_buf = read_entire_file(in_path, &in_sz);
    if (!in_buf) return 1;

    if (in_sz < 32u || read_be32(in_buf) != DTBO_MAGIC) {
        fprintf(stderr, "ERROR: invalid DTBO magic in '%s'\n", in_path);
        free(in_buf);
        return 1;
    }

    uint32_t magic  = read_be32(in_buf + 0);
    uint32_t hsz    = read_be32(in_buf + 8);
    uint32_t esz    = read_be32(in_buf + 12);
    uint32_t ec     = read_be32(in_buf + 16);
    uint32_t eo     = read_be32(in_buf + 20);
    uint32_t page   = read_be32(in_buf + 24);
    uint32_t ver    = read_be32(in_buf + 28);

    if (hsz != 32u || esz < 32u || eo < 32u || ec == 0u || (size_t)eo + (size_t)ec * esz > in_sz) {
        fprintf(stderr, "ERROR: corrupt DTBO table header\n");
        free(in_buf);
        return 1;
    }

    uint8_t **out_blobs = (uint8_t **)xmalloc(ec * sizeof(uint8_t *));
    size_t   *out_lens  = (size_t *)xmalloc(ec * sizeof(size_t));
    memset(out_blobs, 0, ec * sizeof(uint8_t *));
    size_t patched_entries = 0u;
    int rc = 0;

    for (uint32_t i = 0; i < ec; i++) {
        const uint8_t *ent = in_buf + eo + (size_t)i * esz;
        uint32_t dt_sz  = read_be32(ent + 0);
        uint32_t dt_off = read_be32(ent + 4);
        if ((size_t)dt_off + dt_sz > in_sz) {
            fprintf(stderr, "ERROR: entry %u out of bounds\n", i);
            rc = 1; goto cleanup;
        }

        FdtDoc doc;
        if (parse_fdt(in_buf + dt_off, dt_sz, &doc) != 0) {
            rc = 1; goto cleanup;
        }

        NodeList nl = { NULL, 0u, 0u };
        walk_panel_timings(doc.root, &nl);
        if (nl.cnt == 0u) {
            out_blobs[i] = (uint8_t *)xmalloc(dt_sz);
            memcpy(out_blobs[i], in_buf + dt_off, dt_sz);
            out_lens[i] = dt_sz;
            free(nl.items);
            fdt_doc_free(&doc);
            continue;
        }

        for (size_t k = 0; k < nl.cnt; k++) {
            FdtNode *timings = nl.items[k];
            if (timings->child_cnt != 4u ||
                strcmp(timings->children[0]->name, "timing@0") != 0 ||
                strcmp(timings->children[1]->name, "timing@1") != 0 ||
                strcmp(timings->children[2]->name, "timing@2") != 0 ||
                strcmp(timings->children[3]->name, "timing@3") != 0) {
                fprintf(stderr, "ERROR: entry %u panel already patched or unexpected timings (%zu children)\n",
                        i, timings->child_cnt);
                free(nl.items);
                fdt_doc_free(&doc);
                rc = 1; goto cleanup;
            }

            const FdtNode *stock_t3 = timings->children[3];
            FdtNode *t4 = build_oc_timing(stock_t3, "timing@4", 4u, 165u, 5454u, PHY_165);
            if (!t4) {
                free(nl.items); fdt_doc_free(&doc); rc = 1; goto cleanup;
            }
            FdtNode *t5 = NULL;
            if (target_mode >= 185) {
                t5 = build_oc_timing(stock_t3, "timing@5", 5u, 185u, 4865u, PHY_185);
                if (!t5) {
                    fdt_node_free(t4); free(nl.items); fdt_doc_free(&doc); rc = 1; goto cleanup;
                }
            }
            FdtNode *t6 = NULL;
            if (target_mode == 200) {
                t6 = build_oc_timing(stock_t3, "timing@6", 6u, 200u, 4500u, PHY_200);
                if (!t6) {
                    fdt_node_free(t5); fdt_node_free(t4); free(nl.items); fdt_doc_free(&doc); rc = 1; goto cleanup;
                }
            }

            for (size_t m = 0; m < 4u; m++) {
                if (apply_sw_restore(timings->children[m]) != 0) {
                    fdt_node_free(t6); fdt_node_free(t5); fdt_node_free(t4);
                    free(nl.items); fdt_doc_free(&doc); rc = 1; goto cleanup;
                }
            }

            node_add_child(timings, t4);
            if (t5) node_add_child(timings, t5);
            if (t6) node_add_child(timings, t6);
        }

        if (serialize_fdt(&doc, &out_blobs[i], &out_lens[i]) != 0) {
            free(nl.items); fdt_doc_free(&doc); rc = 1; goto cleanup;
        }
        patched_entries++;
        free(nl.items);
        fdt_doc_free(&doc);
    }

    if (patched_entries == 0u) {
        fprintf(stderr, "ERROR: no bf237_rm692h5 panel nodes found\n");
        rc = 2; goto cleanup;
    }

    size_t body_off = (size_t)eo + (size_t)ec * esz;
    size_t total_content = body_off;
    for (uint32_t i = 0; i < ec; i++) total_content += out_lens[i];

    if (total_content > in_sz) {
        fprintf(stderr, "ERROR: patched DTBO content (%zu B) exceeds input size (%zu B)\n",
                total_content, in_sz);
        rc = 1; goto cleanup;
    }

    uint8_t *out_img = (uint8_t *)calloc(1u, in_sz);
    if (!out_img) {
        fprintf(stderr, "ERROR: OOM allocating output image\n");
        rc = 2; goto cleanup;
    }

    write_be32(out_img + 0,  magic);
    write_be32(out_img + 4,  (uint32_t)total_content);
    write_be32(out_img + 8,  hsz);
    write_be32(out_img + 12, esz);
    write_be32(out_img + 16, ec);
    write_be32(out_img + 20, eo);
    write_be32(out_img + 24, page);
    write_be32(out_img + 28, ver);

    size_t cur = body_off;
    for (uint32_t i = 0; i < ec; i++) {
        uint8_t *dst_ent = out_img + eo + (size_t)i * esz;
        memcpy(dst_ent, in_buf + eo + (size_t)i * esz, esz);
        write_be32(dst_ent + 0, (uint32_t)out_lens[i]);
        write_be32(dst_ent + 4, (uint32_t)cur);
        memcpy(out_img + cur, out_blobs[i], out_lens[i]);
        cur += out_lens[i];
    }

    FILE *ofp = fopen(out_path, "wb");
    if (!ofp) {
        fprintf(stderr, "ERROR: cannot open '%s' for writing\n", out_path);
        free(out_img);
        rc = 1; goto cleanup;
    }
    size_t wr = fwrite(out_img, 1u, in_sz, ofp);
    int fl = fflush(ofp);
    fclose(ofp);
    free(out_img);
    if (wr != in_sz || fl != 0) {
        fprintf(stderr, "ERROR: short write on '%s' (%zu/%zu)\n", out_path, wr, in_sz);
        rc = 1; goto cleanup;
    }

    printf("PATCHED_OK mode=%d entries=%u patched=%zu content_bytes=%zu image_bytes=%zu\n",
           target_mode, ec, patched_entries, total_content, in_sz);

cleanup:
    for (uint32_t i = 0; i < ec; i++) free(out_blobs[i]);
    free(out_blobs);
    free(out_lens);
    free(in_buf);
    return rc;
}

static void usage(const char *argv0) {
    fprintf(stderr, "Usage:\n  %s --inspect <dtbo.img>\n  %s <input.img> <output.img> --mode <165|185|200>\n",
            argv0, argv0);
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--inspect") == 0) {
        size_t sz = 0u;
        uint8_t *buf = read_entire_file(argv[2], &sz);
        if (!buf) return 1;
        int rc = inspect_dtbo(buf, sz);
        free(buf);
        return rc;
    }
    if (argc == 5 && strcmp(argv[3], "--mode") == 0) {
        int mode = 0;
        if (strcmp(argv[4], "165") == 0) mode = 165;
        else if (strcmp(argv[4], "185") == 0) mode = 185;
        else if (strcmp(argv[4], "200") == 0) mode = 200;
        else {
            usage(argv[0]);
            return 1;
        }
        return patch_dtbo(argv[1], argv[2], mode);
    }
    usage(argv[0]);
    return 1;
}
