#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace av::core {

// Synchronous, thread-safe signal with multiple slots.
//
// emit() calls the slots on the emitting thread, in connection order. It takes a snapshot
// of the slots first, so a slot may connect or disconnect without deadlocking.
// Signals are for control and UI events. Do not emit from the audio callback.
//
// The Signal must outlive every ScopedConnection that refers to it.
template <class... Args> class Signal {
public:
    using Slot = std::function<void(Args...)>;
    using ConnectionId = std::uint64_t;

    // Disconnects its slot when destroyed or reset.
    class ScopedConnection {
    public:
        ScopedConnection() noexcept = default;
        ScopedConnection(Signal &signal, ConnectionId id) noexcept : signal_(&signal), id_(id) {}

        ScopedConnection(ScopedConnection &&other) noexcept
            : signal_(std::exchange(other.signal_, nullptr)), id_(other.id_) {}

        ScopedConnection &operator=(ScopedConnection &&other) noexcept {
            if (this != &other) {
                reset();
                signal_ = std::exchange(other.signal_, nullptr);
                id_ = other.id_;
            }
            return *this;
        }

        ScopedConnection(const ScopedConnection &) = delete;
        ScopedConnection &operator=(const ScopedConnection &) = delete;

        ~ScopedConnection() { reset(); }

        void reset() noexcept {
            if (signal_ != nullptr) {
                signal_->disconnect(id_);
                signal_ = nullptr;
            }
        }

    private:
        Signal *signal_ = nullptr;
        ConnectionId id_ = 0;
    };

    ConnectionId connect(Slot slot) {
        std::lock_guard lock(mutex_);
        const ConnectionId id = ++next_id_;
        slots_.push_back(Entry{id, std::move(slot)});
        return id;
    }

    [[nodiscard]] ScopedConnection connect_scoped(Slot slot) {
        const ConnectionId id = connect(std::move(slot));
        return ScopedConnection(*this, id);
    }

    // Returns false when the id is unknown (for example, already disconnected).
    bool disconnect(ConnectionId id) {
        std::lock_guard lock(mutex_);
        const auto it = std::find_if(slots_.begin(), slots_.end(),
                                     [id](const Entry &entry) { return entry.id == id; });
        if (it == slots_.end()) {
            return false;
        }
        slots_.erase(it);
        return true;
    }

    void emit(Args... args) const {
        std::vector<Slot> snapshot;
        {
            std::lock_guard lock(mutex_);
            snapshot.reserve(slots_.size());
            for (const Entry &entry : slots_) {
                snapshot.push_back(entry.slot);
            }
        }
        for (const Slot &slot : snapshot) {
            slot(args...);
        }
    }

    [[nodiscard]] std::size_t slot_count() const {
        std::lock_guard lock(mutex_);
        return slots_.size();
    }

private:
    struct Entry {
        ConnectionId id = 0;
        Slot slot;
    };

    mutable std::mutex mutex_;
    std::vector<Entry> slots_;
    ConnectionId next_id_ = 0;
};

} // namespace av::core
