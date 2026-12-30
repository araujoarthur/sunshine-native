#pragma once
#include <stddef.h>
#include <stdint.h>

// Views into one VISE event, or into a joined Sunshine page. No allocations
// or CRT dependency. Reject malformed strings, numbers and deep nesting.
namespace wire {
inline bool same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
template<size_t N> struct Text {
    char s[N];
    size_t n;
    void clear() { n = 0; s[0] = 0; }
    bool put(char c) {
        if (n >= N-1 || !c) return false;
        s[n++] = c; s[n] = 0; return true;
    }
    bool append(const char* p) { while (*p) if (!put(*p++)) return false; return true; }
    void set(const char* p) { clear(); append(p); }
    void number(unsigned v, bool comma = false) {
        char digits[10]; int i = 0;
        do { digits[i++] = char('0' + v%10); v /= 10; } while (v);
        while (i) { put(digits[--i]); if (comma && i && !(i%3)) put(','); }
    }
    void dollars(int v) {
        if (v < 0) { append("Unavailable"); return; }
        put('$'); number(unsigned(v),true);
    }
    bool is(const char* p) const { return same(s,p); }
};

struct Reader {
    const char* p;
    const char* end;
    char peek() const { return p == end ? 0 : *p; }
    bool take(char c) { if (p == end || *p != c) return false; ++p; return true; }
    void ws() { while (take(' ') || take('\t') || take('\n') || take('\r')) {} }
    bool digit() const { return peek() >= '0' && peek() <= '9'; }
    bool digits() { if (!digit()) return false; while (digit()) ++p; return true; }
    bool word(const char* s) { while (*s) if (!take(*s++)) return false; return true; }
    int escaped() {
        if (p == end) return -1;
        char c = *p++;
        if (c == '"' || c == '\\' || c == '/') return c;
        if (c == 'n' || c == 'r' || c == 't' || c == 'b' || c == 'f') return ' ';
        if (c != 'u') return -1;
        int v = 0;
        for (int i=0; i<4; ++i) {
            if (p == end) return -1;
            c = *p++;
            int d = c>='0' && c<='9' ? c-'0' : c>='a' && c<='f' ? c-'a'+10 : c>='A' && c<='F' ? c-'A'+10 : -1;
            if (d < 0) return -1;
            v = v*16+d;
        }
        return v >= 32 && v < 127 ? v : '?';
    }
    bool string() {
        if (!take('"')) return false;
        while (p < end) {
            if (take('"')) return true;
            if (uint8_t(*p) < 32) return false;
            if (take('\\')) { if (escaped() < 0) return false; }
            else ++p;
        }
        return false;
    }
    bool skip(unsigned depth=0) {
        if (depth > 24) return false;
        ws();
        if (peek() == '"') return string();
        if (peek() == '{' || peek() == '[') {
            bool object = *p++ == '{';
            char close = object ? '}' : ']';
            ws();
            if (take(close)) return true;
            do {
                ws();
                if (object) { if (!string()) return false; ws(); if (!take(':')) return false; }
                if (!skip(depth+1)) return false;
                ws();
            } while (take(','));
            return take(close);
        }
        if (peek() == 't') return word("true");
        if (peek() == 'f') return word("false");
        if (peek() == 'n') return word("null");
        take('-');
        if (!take('0') && !digits()) return false;
        if (take('.') && !digits()) return false;
        if (take('e') || take('E')) {
            if (!take('-')) take('+');
            return digits();
        }
        return true;
    }
};
struct Json {
    const char *p, *end;
    static Json read(const char* data, size_t len) {
        if (!data || !len) return {};
        Reader r{data,data+len}; r.ws(); auto start = r.p;
        if (!r.skip()) return {};
        Json v{start,r.p}; r.ws(); return r.p == r.end ? v : Json{};
    }
    char kind() const { return p ? *p : 0; }
    bool yes() const { return kind() == 't'; }
    bool is(const char* s) const {
        if (kind() != '"') return false;
        auto q = p+1;
        while (q < end-1 && *s && *q == *s) { ++q; ++s; }
        return !*s && q == end-1;
    }
    int num(int fallback=-1) const {
        if (kind() < '0' || kind() > '9') return fallback;
        int64_t v=0;
        auto q=p;
        while (q<end && *q>='0' && *q<='9') {
            v = 10*v + (*q++-'0');
            if (v > 2147483647) return fallback;
        }
        if (q < end && *q == '.') { ++q; while (q < end && *q == '0') ++q; }
        return q == end ? int(v) : fallback;
    }
    template<size_t N> bool append(Text<N>& dst, bool display=false) const {
        if (kind() != '"') return false;
        Reader r{p+1,end-1};
        while (r.p < r.end) {
            int c = r.take('\\') ? r.escaped() : uint8_t(*r.p++);
            if (display && c >= 128) {
                if (c < 192) continue;
                c = '?';
            }
            if (c < 0 || !dst.put(char(c))) return false;
        }
        return true;
    }
    template<size_t N> void show(Text<N>& dst) const { dst.clear(); append(dst,true); }
    // Each value is already validated by read(). Visit array values in wire order.
    template<class F> bool each(F visit) const {
        if (kind() == '{') { Reader e{p+1,end-1}; e.ws(); return e.p == e.end; } // Core.json({})
        if (kind() != '[') return false;
        Reader r{p+1,end-1}; r.ws();
        int index=0;
        while (r.p < r.end) {
            auto start=r.p;
            if (!r.skip() || !visit(Json{start,r.p},index++)) return false;
            r.ws(); if (!r.take(',')) break;
            r.ws();
        }
        return r.p == r.end;
    }
    Json get(const char* name) const {
        if (kind() != '{') return {};
        Reader r{p+1,end-1}; r.ws();
        while (r.p < r.end) {
            auto key = r.p;
            if (!r.string()) return {};
            bool found = Json{key,r.p}.is(name);
            r.ws(); if (!r.take(':')) return {};
            r.ws(); auto start = r.p;
            if (!r.skip()) return {};
            if (found) return {start,r.p};
            r.ws(); if (!r.take(',')) break;
            r.ws();
        }
        return {};
    }
    template<size_t N> bool join(Text<N>& dst) const {
        return kind() == '[' && each([&](Json v, int){ return v.append(dst); });
    }
};
}
