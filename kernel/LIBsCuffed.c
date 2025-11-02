#include <stdint.h>
#include <stddef.h>

__attribute__((noreturn))
void __stack_chk_fail(void) {
    // Hang or reboot
    while(1);
}

__attribute__((noreturn))
void __stack_chk_fail_local(void) {
    __stack_chk_fail();
}
#define HEAP_START 0x100000  // 1 MB
#define HEAP_SIZE  0x100000  // 1 MB
#define ALIGN4(x) (((x) + 3) & ~3U)

typedef struct header {
    uint32_t size;          // total block size including header
    struct header *next;
    uint8_t free;
} header_t;

#define HEADER_SIZE (sizeof(header_t))

static uint8_t * const heap_start = (uint8_t *)HEAP_START;
static const uint32_t heap_size = HEAP_SIZE;
static header_t *heap_head = NULL;

// ----------------------
// Heap initialization
// ----------------------
static void heap_init(void) {
    if (heap_head) return;
    heap_head = (header_t *)heap_start;
    heap_head->size = heap_size;
    heap_head->next = NULL;
    heap_head->free = 1;
}

// ----------------------
// Split a block if it's bigger than needed
// ----------------------
static void split_block(header_t *b, uint32_t size) {
    if (b->size <= size + HEADER_SIZE) return;
    header_t *newb = (header_t *)((uint8_t *)b + size);
    newb->size = b->size - size;
    newb->next = b->next;
    newb->free = 1;
    b->size = size;
    b->next = newb;
}

// ----------------------
// Coalesce adjacent free blocks
// ----------------------
static void coalesce() {
    header_t *cur = heap_head;
    while (cur && cur->next) {
        if (cur->free && cur->next->free) {
            cur->size += cur->next->size;
            cur->next = cur->next->next;
        } else {
            cur = cur->next;
        }
    }
}

// ----------------------
// Find free block
// ----------------------
static header_t *find_free(uint32_t size) {
    header_t *cur = heap_head;
    while (cur) {
        if (cur->free && cur->size >= size) return cur;
        cur = cur->next;
    }
    return NULL;
}

// ----------------------
// Convert between header and payload
// ----------------------
static void *header_to_payload(header_t *h) { return (uint8_t *)h + HEADER_SIZE; }
static header_t *payload_to_header(void *p) { return (header_t *)((uint8_t *)p - HEADER_SIZE); }

// ----------------------
// Public API
// ----------------------
void *malloc(size_t size) {
    if (!size) return NULL;
    heap_init();

    uint32_t req = ALIGN4(size);
    uint32_t total = req + HEADER_SIZE;

    header_t *blk = find_free(total);
    if (!blk) return NULL;

    split_block(blk, total);
    blk->free = 0;
    return header_to_payload(blk);
}

void free(void *ptr) {
    if (!ptr) return;
    header_t *h = payload_to_header(ptr);
    if ((uint8_t *)h < heap_start || (uint8_t *)h >= heap_start + heap_size) return;
    h->free = 1;
    coalesce();
}

void *realloc(void *ptr, size_t size) {
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }

    header_t *h = payload_to_header(ptr);
    uint32_t req = ALIGN4(size);
    uint32_t total = req + HEADER_SIZE;

    if (h->size >= total) {
        split_block(h, total);
        return ptr;
    }

    // Try to expand into next block if free
    if (h->next && h->next->free && h->size + h->next->size >= total) {
        h->size += h->next->size;
        h->next = h->next->next;
        split_block(h, total);
        return ptr;
    }

    // Otherwise, allocate new block and copy
    void *newp = malloc(size);
    if (!newp) return NULL;
    uint32_t copy_size = h->size - HEADER_SIZE;
    if (copy_size > size) copy_size = size;
    for (uint32_t i = 0; i < copy_size; i++)
        ((uint8_t *)newp)[i] = ((uint8_t *)ptr)[i];
    free(ptr);
    return newp;
}

void *calloc(size_t nmemb, size_t size) {
    uint64_t total = (uint64_t)nmemb * size;
    if (!total || total > 0xFFFFFFFF) return NULL;
    void *p = malloc((size_t)total);
    if (!p) return NULL;
    uint8_t *b = (uint8_t *)p;
    for (size_t i = 0; i < (size_t)total; i++) b[i] = 0;
    return p;
}


// string.h

#include <stddef.h>
#include <stdint.h>

// ----------------------
// Memory manipulation
// ----------------------
void *memcpy(void *dest, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
    return dest;
}

void *memmove(void *dest, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dest;
}

int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) return (int)pa[i] - (int)pb[i];
    }
    return 0;
}

void *memset(void *s, int c, size_t n) {
    uint8_t *p = (uint8_t *)s;
    while (n--) *p++ = (uint8_t)c;
    return s;
}

// ----------------------
// String functions
// ----------------------
size_t strlen(const char *s) {
    size_t len = 0;
    while (*s++) len++;
    return len;
}

char *strcpy(char *dest, const char *src) {
    char *r = dest;
    while ((*dest++ = *src++));
    return r;
}

char *strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i]; i++) dest[i] = src[i];
    for (; i < n; i++) dest[i] = '\0';
    return dest;
}

char *strcat(char *dest, const char *src) {
    char *d = dest;
    while (*d) d++;
    while ((*d++ = *src++));
    return dest;
}

char *strncat(char *dest, const char *src, size_t n) {
    char *d = dest;
    while (*d) d++;
    size_t i;
    for (i = 0; i < n && src[i]; i++) d[i] = src[i];
    d[i] = '\0';
    return dest;
}

int strcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) return (unsigned char)a[i] - (unsigned char)b[i];
        if (!a[i]) return 0;
    }
    return 0;
}

char *strchr(const char *s, int c) {
    while (*s) {
        if (*s == (char)c) return (char *)s;
        s++;
    }
    return c == 0 ? (char *)s : NULL;
}

char *strrchr(const char *s, int c) {
    const char *last = NULL;
    while (*s) {
        if (*s == (char)c) last = s;
        s++;
    }
    return (char)c == 0 ? (char *)s : (char *)last;
}

char *strdup(const char *s) {
    size_t len = strlen(s);
    char *dup = (char *)malloc(len + 1);
    if (!dup) return NULL;
    for (size_t i = 0; i <= len; i++) dup[i] = s[i];
    return dup;
}

#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#define VGA_ADDR ((uint16_t*)0xB8000)
#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_COLOR 0x07  // light gray on black

static uint16_t cursor_pos = 0;

static inline void outb(uint16_t port, uint8_t val) {
    asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static void update_cursor(void) {
    uint16_t pos = cursor_pos;
    outb(0x3D4, 0x0F);
    outb(0x3D5, pos & 0xFF);
    outb(0x3D4, 0x0E);
    outb(0x3D5, (pos >> 8) & 0xFF);
}

static void scroll_if_needed() {
    if (cursor_pos >= VGA_WIDTH * VGA_HEIGHT) {
        for (int i = 0; i < (VGA_HEIGHT - 1) * VGA_WIDTH; i++)
            VGA_ADDR[i] = VGA_ADDR[i + VGA_WIDTH];
        for (int i = (VGA_HEIGHT - 1) * VGA_WIDTH; i < VGA_WIDTH * VGA_HEIGHT; i++)
            VGA_ADDR[i] = (VGA_COLOR << 8) | ' ';
        cursor_pos -= VGA_WIDTH;
    }
}

static void fb_putchar(char c) {
    if (c == '\n') {
        cursor_pos = (cursor_pos / VGA_WIDTH + 1) * VGA_WIDTH;
    } else if (c == '\r') {
        cursor_pos -= cursor_pos % VGA_WIDTH;
    } else {
        VGA_ADDR[cursor_pos++] = (VGA_COLOR << 8) | c;
    }
    scroll_if_needed();
    update_cursor();
}

static void print_char_dest(char **dest, char c) {
    if (dest) {
        **dest = c;
        (*dest)++;
    } else {
        fb_putchar(c);
    }
}

static void print_str_dest(char **dest, const char *s) {
    if (!s) s = "(null)";
    while (*s) print_char_dest(dest, *s++);
}

static void print_num_dest(char **dest, unsigned long num, int base, int is_signed) {
    char buf[32];
    int i = 0;
    if (is_signed && (long)num < 0) {
        print_char_dest(dest, '-');
        num = -(long)num;
    }
    if (num == 0) { print_char_dest(dest, '0'); return; }
    while (num) {
        int r = num % base;
        buf[i++] = (r < 10) ? '0' + r : 'a' + r - 10;
        num /= base;
    }
    while (i--) print_char_dest(dest, buf[i]);
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list args) {
    char *ptr = buf;
    char *end = buf ? buf + size : NULL;

    while (*fmt) {
        if (*fmt != '%') {
            if (!buf) fb_putchar(*fmt);
            else if (ptr && ptr < end) *ptr++ = *fmt;
            fmt++;
            continue;
        }

        fmt++;
        if (!*fmt) break;

        switch (*fmt) {
            case 'c': print_char_dest(&ptr, (char)va_arg(args, int)); break;
            case 's': print_str_dest(&ptr, va_arg(args, char*)); break;
            case 'd': case 'i': print_num_dest(&ptr, va_arg(args, int), 10, 1); break;
            case 'u': print_num_dest(&ptr, va_arg(args, unsigned int), 10, 0); break;
            case 'x': print_num_dest(&ptr, va_arg(args, unsigned int), 16, 0); break;
            case 'X': {
                char tmp[32]; int n = 0;
                unsigned int num = va_arg(args, unsigned int);
                if (num == 0) tmp[n++] = '0';
                while (num) { int r = num % 16; tmp[n++] = (r < 10)? '0'+r : 'A'+r-10; num/=16; }
                while (n--) print_char_dest(&ptr, tmp[n]);
                break;
            }
            case 'p': print_str_dest(&ptr, "0x"); print_num_dest(&ptr, (uintptr_t)va_arg(args, void*), 16, 0); break;
            case '%': print_char_dest(&ptr, '%'); break;
            default: print_char_dest(&ptr, *fmt); break;
        }
        fmt++;
    }

    if (ptr && size > 0) {
        if (ptr < end) *ptr = '\0';
        else buf[size-1] = '\0';
    }

    return ptr ? (int)(ptr - buf) : 0;
}

int printf(const char *fmt, ...) {
    va_list args; va_start(args, fmt);
    int r = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    return r;
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list args; va_start(args, fmt);
    int r = vsnprintf(buf, (size_t)-1, fmt, args);
    va_end(args);
    return r;
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list args; va_start(args, fmt);
    int r = vsnprintf(buf, size, fmt, args);
    va_end(args);
    return r;
}

int vsprintf(char *buf, const char *fmt, va_list args) {
    return vsnprintf(buf, (size_t)-1, fmt, args);
}