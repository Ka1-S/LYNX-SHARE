#pragma once
// Round 190sp (0.1.33 perf block E, QUEUE item 13): a std::vector whose buffer the undo history can share.
//
// The undo history keeps one copy of the song per step (AudioEngine::saveUndoStep). A big project's copy is mostly a few
// containers that one edit leaves alone (Patience, Live 12's demo: the patterns' notes and the Patcher graphs' nodes are
// 81 % of its 7.2 MB), so 100 steps held ~0.7 GB. CowVector<T> behaves as std::vector<T> (the same members, iterators and
// conversion to const std::vector<T>&; a function that takes a std::vector<T>& gets `edit()`), with one difference: a copy
// made while a ShareCopies scope is open (the history's copies only) shares the buffer instead of copying it, and the first
// change through either side copies the buffer for itself first ("copy on write"). Every other copy is a deep copy, as
// std::vector's. A buffer that is shared is never written, so a history step holds exactly the song it was taken from,
// without comparing anything. A read through a non-const vector (operator[], begin(), a range-for over a non-const song)
// counts as a change: read shared songs through `std::as_const` where it runs at every edit.
//
// Rules (they hold for std::vector too, but matter more here): a reference, pointer or iterator into the elements is only
// good until the vector is next copied for the history (AudioEngine::editSong / editLevels / editSongPatternOrder take
// that copy before they run their edit); the modifiers that take iterators (insert, erase, emplace) accept iterators of
// either the const or the non-const view and work out their position before the buffer is made unique.
//
// Round 190sz (QUEUE item 54): the channel list, the mixer, each insert's effect slots, the other arrangements' clips, the
// automation clips and their points, and the plugin states (ChannelDef::pluginState, EffectSlot::state, PluginRef::state
// as a CowString) are CowVectors too. A buffer copied because it was shared copies its elements inside a ShareCopies
// scope, so the containers in them stay shared: a channel's level changed copies the channel list (its ChannelDefs), not
// every channel's plugin state. CowReads lets code that only reads go through a non-const view without copying.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

namespace lynx
{
namespace cowdetail
{
inline int& shareDepth() noexcept
{
    thread_local int depth = 0;
    return depth;
}
// buffers copied because they were shared (each one an edit's first change of a container the history holds; for checks)
inline std::atomic<std::uint64_t>& sharedCopies() noexcept
{
    static std::atomic<std::uint64_t> n { 0 };
    return n;
}
// round 190sz: the bytes those copies took (their elements' own size; for checks)
inline std::atomic<std::uint64_t>& sharedCopyBytes() noexcept
{
    static std::atomic<std::uint64_t> n { 0 };
    return n;
}
// round 190sz: called on every such copy when set (the audit of non-const reads: --undomem190sp --trace prints where
// it happened); `what` is the element type's name, `bytes` its elements' size
using SharedCopyHook = void (*) (const char* what, std::size_t bytes);
inline std::atomic<SharedCopyHook>& sharedCopyHook() noexcept
{
    static std::atomic<SharedCopyHook> hook { nullptr };
    return hook;
}
inline void countSharedCopy (const char* what, std::size_t bytes) noexcept
{
    sharedCopies().fetch_add (1, std::memory_order_relaxed);
    sharedCopyBytes().fetch_add (bytes, std::memory_order_relaxed);
    if (const auto hook = sharedCopyHook().load (std::memory_order_relaxed))
        hook (what, bytes);
}
} // namespace cowdetail

namespace cowdetail
{
inline int& readDepth() noexcept
{
    thread_local int depth = 0;
    return depth;
}
} // namespace cowdetail

// Round 190sz: while one is open on this thread, a read through a non-const CowVector (operator[], begin(), front()...)
// reads its buffer as it is, shared or not, instead of copying it first. Only for code that reads: the editors' lookups
// through a locator that takes a Song& (a std::function<ChannelDef* (Song&)> also used for edits) and return a const
// pointer, e.g. `cowRead ([&] { return locate (const_cast<Song&> (engine.getSong())); })`. A change made inside one
// would reach the undo history's copy: edit(), the modifiers and assignments still copy a shared buffer first.
struct CowReads
{
    CowReads() noexcept { ++cowdetail::readDepth(); }
    ~CowReads() { --cowdetail::readDepth(); }
    CowReads (const CowReads&) = delete;
    CowReads& operator= (const CowReads&) = delete;
    static bool active() noexcept { return cowdetail::readDepth() > 0; }
};
template <typename Fn>
auto cowRead (Fn&& fn)
{
    const CowReads reads;
    return fn();
}

// While one is open on this thread, copies of CowVectors share their buffers (the undo history's copies of the song).
struct ShareCopies
{
    ShareCopies() noexcept { ++cowdetail::shareDepth(); }
    ~ShareCopies() { --cowdetail::shareDepth(); }
    ShareCopies (const ShareCopies&) = delete;
    ShareCopies& operator= (const ShareCopies&) = delete;
    static bool active() noexcept { return cowdetail::shareDepth() > 0; }
};

template <typename T>
class CowVector
{
public:
    using vector_type = std::vector<T>;
    using value_type = T;
    using allocator_type = typename vector_type::allocator_type;
    using size_type = typename vector_type::size_type;
    using difference_type = typename vector_type::difference_type;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = typename vector_type::iterator;
    using const_iterator = typename vector_type::const_iterator;
    using reverse_iterator = typename vector_type::reverse_iterator;
    using const_reverse_iterator = typename vector_type::const_reverse_iterator;

    CowVector() noexcept = default;
    CowVector (std::initializer_list<T> list) { if (list.size() > 0) p = std::make_shared<vector_type> (list); }
    explicit CowVector (size_type n) { if (n > 0) p = std::make_shared<vector_type> (n); }
    CowVector (size_type n, const T& value) { if (n > 0) p = std::make_shared<vector_type> (n, value); }
    template <typename It, typename = typename std::iterator_traits<It>::iterator_category>
    CowVector (It first, It last) : p (std::make_shared<vector_type> (first, last)) {}
    CowVector (const vector_type& v) { if (! v.empty()) p = std::make_shared<vector_type> (v); }
    CowVector (vector_type&& v) { if (! v.empty()) p = std::make_shared<vector_type> (std::move (v)); }

    CowVector (const CowVector& o) : p (copyOf (o)) {}
    CowVector (CowVector&& o) noexcept = default;
    CowVector& operator= (const CowVector& o)
    {
        if (this != &o)
            p = copyOf (o);
        return *this;
    }
    CowVector& operator= (CowVector&& o) noexcept = default;
    CowVector& operator= (const vector_type& v)
    {
        if (p != nullptr && p.use_count() == 1)
            *p = v;
        else
            p = v.empty() ? nullptr : std::make_shared<vector_type> (v);
        return *this;
    }
    CowVector& operator= (vector_type&& v)
    {
        if (p != nullptr && p.use_count() == 1)
            *p = std::move (v);
        else
            p = v.empty() ? nullptr : std::make_shared<vector_type> (std::move (v));
        return *this;
    }
    CowVector& operator= (std::initializer_list<T> list) { return *this = vector_type (list); }

    // ---- reading (never copies) ----
    const vector_type& vec() const noexcept { return p != nullptr ? *p : none(); }
    operator const vector_type&() const noexcept { return vec(); }
    size_type size() const noexcept { return p != nullptr ? p->size() : 0; }
    bool empty() const noexcept { return p == nullptr || p->empty(); }
    size_type capacity() const noexcept { return p != nullptr ? p->capacity() : 0; }
    size_type max_size() const noexcept { return vec().max_size(); }
    const T& operator[] (size_type i) const noexcept { return (*p)[i]; }
    const T& at (size_type i) const { return vec().at (i); }
    const T& front() const noexcept { return p->front(); }
    const T& back() const noexcept { return p->back(); }
    const T* data() const noexcept { return p != nullptr ? p->data() : nullptr; }
    const_iterator begin() const noexcept { return vec().begin(); }
    const_iterator end() const noexcept { return vec().end(); }
    const_iterator cbegin() const noexcept { return vec().cbegin(); }
    const_iterator cend() const noexcept { return vec().cend(); }
    const_reverse_iterator rbegin() const noexcept { return vec().rbegin(); }
    const_reverse_iterator rend() const noexcept { return vec().rend(); }
    const_reverse_iterator crbegin() const noexcept { return vec().crbegin(); }
    const_reverse_iterator crend() const noexcept { return vec().crend(); }
    allocator_type get_allocator() const noexcept { return vec().get_allocator(); }

    // the buffer is the same object as `o`'s (shared by a history copy, not changed since)
    bool sharesWith (const CowVector& o) const noexcept { return p != nullptr && p == o.p; }
    bool isShared() const noexcept { return p != nullptr && p.use_count() > 1; }
    const void* identity() const noexcept { return p.get(); }

    // ---- writing (the buffer is made this vector's own first) ----
    // (round 190sz: the common case, a buffer of its own, inline; making one or copying a shared one out of line)
    vector_type& edit()
    {
        if (p != nullptr && p.use_count() == 1)
            return *p;
        return makeOwn();
    }
    T& operator[] (size_type i) { return access()[i]; }
    T& at (size_type i) { return access().at (i); }
    T& front() { return access().front(); }
    T& back() { return access().back(); }
    // (an empty vector hands out an empty range without making a buffer: no allocation, e.g. on the audio thread, which
    // reads its own copies of the song)
    T* data() { return p != nullptr ? access().data() : nullptr; }
    iterator begin() { return p != nullptr ? access().begin() : noneEditable().begin(); }
    iterator end() { return p != nullptr ? access().end() : noneEditable().end(); }
    reverse_iterator rbegin() { return p != nullptr ? access().rbegin() : noneEditable().rbegin(); }
    reverse_iterator rend() { return p != nullptr ? access().rend() : noneEditable().rend(); }

    void clear() noexcept
    {
        if (p != nullptr && p.use_count() == 1)
            p->clear();
        else
            p = nullptr;
    }
    void reserve (size_type n) { edit().reserve (n); }
    void shrink_to_fit() { if (p != nullptr && p.use_count() == 1) p->shrink_to_fit(); }
    void resize (size_type n) { if (n != size()) edit().resize (n); }
    void resize (size_type n, const T& value) { if (n != size()) edit().resize (n, value); }
    void push_back (const T& value) { edit().push_back (value); }
    void push_back (T&& value) { edit().push_back (std::move (value)); }
    template <typename... Args>
    T& emplace_back (Args&&... args) { return edit().emplace_back (std::forward<Args> (args)...); }
    void pop_back() { edit().pop_back(); }
    template <typename... Args>
    void assign (Args&&... args) { edit().assign (std::forward<Args> (args)...); }
    void assign (std::initializer_list<T> list) { edit().assign (list); }
    void swap (CowVector& o) noexcept { p.swap (o.p); }
    void swap (vector_type& v) { edit().swap (v); }

    // (the position is read before the buffer is made unique: an iterator of the shared buffer stays meaningful)
    iterator erase (const_iterator at)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.erase (v.begin() + i);
    }
    iterator erase (const_iterator first, const_iterator last)
    {
        const auto i = offsetOf (first), j = offsetOf (last);
        auto& v = edit();
        return v.erase (v.begin() + i, v.begin() + j);
    }
    iterator insert (const_iterator at, const T& value)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.insert (v.begin() + i, value);
    }
    iterator insert (const_iterator at, T&& value)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.insert (v.begin() + i, std::move (value));
    }
    iterator insert (const_iterator at, size_type n, const T& value)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.insert (v.begin() + i, n, value);
    }
    template <typename It, typename = typename std::iterator_traits<It>::iterator_category>
    iterator insert (const_iterator at, It first, It last)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.insert (v.begin() + i, first, last);
    }
    iterator insert (const_iterator at, std::initializer_list<T> list)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.insert (v.begin() + i, list);
    }
    template <typename... Args>
    iterator emplace (const_iterator at, Args&&... args)
    {
        const auto i = offsetOf (at);
        auto& v = edit();
        return v.emplace (v.begin() + i, std::forward<Args> (args)...);
    }

    friend bool operator== (const CowVector& a, const CowVector& b) { return a.p == b.p || a.vec() == b.vec(); }
    friend bool operator== (const CowVector& a, const vector_type& b) { return a.vec() == b; }

private:
    std::shared_ptr<vector_type> p; // null = empty

    // the non-const element accessors: the buffer made this vector's own, or inside CowReads the buffer as it is
    vector_type& access()
    {
        if (p != nullptr && (p.use_count() == 1 || CowReads::active()))
            return *p;
        return makeOwn();
    }
    [[gnu::noinline]] vector_type& makeOwn()
    {
        if (p == nullptr)
            p = std::make_shared<vector_type>();
        else if (p.use_count() > 1)
        {
            // round 190sz: the elements' own shared containers (a channel's plugin state, an insert's effect slots...)
            // stay shared with the history's copy: only this level is copied, each inner one when it is next changed
            const ShareCopies inner;
            p = std::make_shared<vector_type> (*p);
            cowdetail::countSharedCopy (typeid (T).name(), p->size() * sizeof (T));
        }
        return *p;
    }

    static const vector_type& none() noexcept
    {
        static const vector_type empty;
        return empty;
    }
    static vector_type& noneEditable() noexcept // (never given an element: only its empty range is handed out)
    {
        static vector_type empty;
        return empty;
    }
    static std::shared_ptr<vector_type> copyOf (const CowVector& o)
    {
        if (o.p == nullptr || o.p->empty())
            return nullptr;
        return ShareCopies::active() ? o.p : std::make_shared<vector_type> (*o.p);
    }
    // (an empty vector's only position is 0: its iterators may come from either static empty vector)
    difference_type offsetOf (const_iterator at) const noexcept { return p != nullptr ? at - p->cbegin() : 0; }
};

template <typename T>
void swap (CowVector<T>& a, CowVector<T>& b) noexcept
{
    a.swap (b);
}

// Round 190sz: a std::string the undo history can share in the same way (a hosted plugin's saved state, PluginRef::state:
// base64 text that can be megabytes, the same in every step until the plugin's settings change). Reading never copies; a
// change (edit(), assignment, clear) makes the text this string's own first. Converts to const std::string&.
class CowString
{
public:
    using size_type = std::string::size_type;
    using const_iterator = std::string::const_iterator;
    static constexpr size_type npos = std::string::npos;

    CowString() noexcept = default;
    CowString (const std::string& s) { if (! s.empty()) p = std::make_shared<std::string> (s); }
    CowString (std::string&& s) { if (! s.empty()) p = std::make_shared<std::string> (std::move (s)); }
    CowString (const char* s) : CowString (std::string (s != nullptr ? s : "")) {}
    CowString (const CowString& o) : p (copyOf (o)) {}
    CowString (CowString&& o) noexcept = default;
    CowString& operator= (const CowString& o)
    {
        if (this != &o)
            p = copyOf (o);
        return *this;
    }
    CowString& operator= (CowString&& o) noexcept = default;
    CowString& operator= (const std::string& s)
    {
        if (p != nullptr && p.use_count() == 1)
            *p = s;
        else
            p = s.empty() ? nullptr : std::make_shared<std::string> (s);
        return *this;
    }
    CowString& operator= (std::string&& s)
    {
        if (p != nullptr && p.use_count() == 1)
            *p = std::move (s);
        else
            p = s.empty() ? nullptr : std::make_shared<std::string> (std::move (s));
        return *this;
    }
    CowString& operator= (const char* s) { return *this = std::string (s != nullptr ? s : ""); }

    // ---- reading (never copies) ----
    const std::string& str() const noexcept { return p != nullptr ? *p : none(); }
    operator const std::string&() const noexcept { return str(); }
    size_type size() const noexcept { return p != nullptr ? p->size() : 0; }
    size_type length() const noexcept { return size(); }
    bool empty() const noexcept { return p == nullptr || p->empty(); }
    const char* data() const noexcept { return str().data(); }
    const char* c_str() const noexcept { return str().c_str(); }
    const_iterator begin() const noexcept { return str().begin(); }
    const_iterator end() const noexcept { return str().end(); }
    char operator[] (size_type i) const noexcept { return (*p)[i]; }
    std::string substr (size_type pos = 0, size_type n = npos) const { return str().substr (pos, n); }
    int compare (const std::string& o) const noexcept { return str().compare (o); }
    bool sharesWith (const CowString& o) const noexcept { return p != nullptr && p == o.p; }
    const void* identity() const noexcept { return p.get(); }

    // ---- writing ----
    std::string& edit()
    {
        if (p == nullptr)
            p = std::make_shared<std::string>();
        else if (p.use_count() > 1)
        {
            p = std::make_shared<std::string> (*p);
            cowdetail::countSharedCopy ("CowString", p->size());
        }
        return *p;
    }
    void clear() noexcept
    {
        if (p != nullptr && p.use_count() == 1)
            p->clear();
        else
            p = nullptr;
    }
    template <typename... Args>
    CowString& assign (Args&&... args)
    {
        edit().assign (std::forward<Args> (args)...);
        return *this;
    }
    void swap (CowString& o) noexcept { p.swap (o.p); }

    friend bool operator== (const CowString& a, const CowString& b) noexcept { return a.p == b.p || a.str() == b.str(); }
    friend bool operator== (const CowString& a, const std::string& b) noexcept { return a.str() == b; }
    friend bool operator== (const CowString& a, const char* b) noexcept { return a.str() == b; }
    friend std::string operator+ (const CowString& a, const std::string& b) { return a.str() + b; }
    friend std::string operator+ (const std::string& a, const CowString& b) { return a + b.str(); }

private:
    std::shared_ptr<std::string> p; // null = empty

    static const std::string& none() noexcept
    {
        static const std::string empty;
        return empty;
    }
    static std::shared_ptr<std::string> copyOf (const CowString& o)
    {
        if (o.p == nullptr || o.p->empty())
            return nullptr;
        return ShareCopies::active() ? o.p : std::make_shared<std::string> (*o.p);
    }
};
} // namespace lynx
