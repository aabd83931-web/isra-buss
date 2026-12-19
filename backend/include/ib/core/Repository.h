/// @file Repository.h
/// @brief Generic in-memory collection of entities (class template).
///
/// Works for value types that have `int id() const` (Area, Bus, Trip) and for
/// polymorphic objects stored as `std::unique_ptr<Base>` (User): the free function
/// template `entityId` is overloaded for both cases.
#pragma once
#include "Errors.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace ib {

template <typename T> int entityId(const T& item) { return item.id(); }
template <typename T> int entityId(const std::unique_ptr<T>& item) { return item->id(); }

template <typename T>
class Repository {
public:
    /// @param notFoundMessage error text used when get() does not find an id
    explicit Repository(std::string notFoundMessage) : notFoundMessage_(std::move(notFoundMessage)) {}

    /// Adds an item (its id must already be set) and returns a reference to the stored copy.
    T& add(T item) {
        items_.push_back(std::move(item));
        return items_.back();
    }

    /// Returns the item or nullptr.
    T* find(int id) noexcept {
        auto it = std::find_if(items_.begin(), items_.end(), [id](const T& x) { return entityId(x) == id; });
        return it == items_.end() ? nullptr : &*it;
    }
    const T* find(int id) const noexcept { return const_cast<Repository*>(this)->find(id); }

    /// Returns the item or throws NotFoundError.
    T& get(int id) {
        if (T* item = find(id)) return *item;
        throw NotFoundError(notFoundMessage_);
    }
    const T& get(int id) const { return const_cast<Repository*>(this)->get(id); }

    bool exists(int id) const noexcept { return find(id) != nullptr; }

    /// Removes the item with this id. Returns true when something was removed.
    bool remove(int id) {
        auto before = items_.size();
        items_.erase(std::remove_if(items_.begin(), items_.end(), [id](const T& x) { return entityId(x) == id; }),
                     items_.end());
        return items_.size() != before;
    }

    /// Removes every item matching the predicate. Returns how many were removed.
    template <typename Pred> size_t removeIf(Pred pred) {
        auto before = items_.size();
        items_.erase(std::remove_if(items_.begin(), items_.end(), pred), items_.end());
        return before - items_.size();
    }

    template <typename Pred> T* findIf(Pred pred) {
        auto it = std::find_if(items_.begin(), items_.end(), pred);
        return it == items_.end() ? nullptr : &*it;
    }
    template <typename Pred> const T* findIf(Pred pred) const { return const_cast<Repository*>(this)->findIf(pred); }

    template <typename Pred> size_t countIf(Pred pred) const {
        return static_cast<size_t>(std::count_if(items_.begin(), items_.end(), pred));
    }

    std::vector<T>& all() noexcept { return items_; }
    const std::vector<T>& all() const noexcept { return items_; }
    size_t size() const noexcept { return items_.size(); }
    void clear() noexcept { items_.clear(); }

    // range-for support:  for (auto& bus : db.buses) ...
    auto begin() noexcept { return items_.begin(); }
    auto end() noexcept { return items_.end(); }
    auto begin() const noexcept { return items_.begin(); }
    auto end() const noexcept { return items_.end(); }

private:
    std::string notFoundMessage_;
    std::vector<T> items_;
};

} // namespace ib
