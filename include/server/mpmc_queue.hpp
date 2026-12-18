
#pragma once

#include <atomic>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>

namespace http_server {

class MpmcQueue {
    enum class State { Free, Used, Retired, Reclaiming };

    struct Node {
        std::atomic<Node*> next{nullptr};
        std::atomic<State> state{State::Free};
        int value = 0;
    };

    struct Hazard {
        std::atomic<Node*> first{nullptr};
        std::atomic<Node*> second{nullptr};
    };

    static_assert(std::atomic<Node*>::is_always_lock_free);
    static_assert(std::atomic<State>::is_always_lock_free);
    static_assert(std::atomic<std::size_t>::is_always_lock_free);

    static constexpr auto order = std::memory_order_seq_cst;

    const std::size_t count_;
    const std::size_t participants_;

    std::unique_ptr<Node[]> nodes_;
    std::unique_ptr<Hazard[]> hazards_;

    std::atomic<Node*> head_{nullptr};
    std::atomic<Node*> tail_{nullptr};
    std::atomic<std::size_t> cursor_{0};

    static std::size_t nodeCount(std::size_t capacity) {
        if (capacity == 0 ||
            capacity == std::numeric_limits<std::size_t>::max()) {
            throw std::invalid_argument("Invalid queue capacity");
        }

        return capacity + 1;
    }

    static std::size_t participantCount(std::size_t count) {
        if (count == 0) {
            throw std::invalid_argument("Invalid participant count");
        }

        return count;
    }

    Hazard& hazardFor(std::size_t slot) {
        if (slot >= participants_) {
            throw std::out_of_range("Invalid participant slot");
        }

        return hazards_[slot];
    }

    class Guard {
        Hazard& hazard_;

    public:
        explicit Guard(Hazard& hazard) : hazard_(hazard) {}

        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;

        ~Guard() {
            hazard_.first.store(nullptr, order);
            hazard_.second.store(nullptr, order);
        }

        Node* protect(const std::atomic<Node*>& source) {
            Node* ptr;

            do {
                ptr = source.load(order);
                hazard_.first.store(ptr, order);
            } while (ptr != source.load(order));

            return ptr;
        }

        void protectNext(Node* ptr) {
            hazard_.second.store(ptr, order);
        }
    };

    void reclaim(Node& node) {
        State expected = State::Retired;

        if (!node.state.compare_exchange_strong(
                expected, State::Reclaiming, order)) {
            return;
        }

        for (std::size_t i = 0; i < participants_; ++i) {
            if (hazards_[i].first.load(order) == &node ||
                hazards_[i].second.load(order) == &node) {

                node.state.store(State::Retired, order);
                return;
            }
        }

        node.state.store(State::Free, order);
    }

    Node* reserveNode(int value) {
        auto index = cursor_.fetch_add(
            1, std::memory_order_relaxed) % count_;

        for (std::size_t i = 0; i < count_; ++i) {
            Node& node = nodes_[index];

            if (node.state.load(order) == State::Retired) {
                reclaim(node);
            }

            State expected = State::Free;

            if (node.state.compare_exchange_strong(
                    expected, State::Used, order)) {

                node.next.store(nullptr, order);
                node.value = value;

                return &node;
            }

            if (++index == count_) index = 0;
        }

        return nullptr;
    }

public:
    explicit MpmcQueue(std::size_t capacity,
                       std::size_t participants)
        : count_(nodeCount(capacity)),
          participants_(participantCount(participants)),
          nodes_(std::make_unique<Node[]>(count_)),
          hazards_(std::make_unique<Hazard[]>(participants_)) {

        nodes_[0].state.store(State::Used, order);

        head_.store(&nodes_[0], order);
        tail_.store(&nodes_[0], order);
    }

    MpmcQueue(const MpmcQueue&) = delete;
    MpmcQueue& operator=(const MpmcQueue&) = delete;

    // Each concurrent participant must use its own slot.
    bool try_push(int value, std::size_t slot) {
        Guard guard(hazardFor(slot));

        Node* node = reserveNode(value);

        if (!node) return false;

        for (;;) {
            Node* tail = guard.protect(tail_);
            Node* next = tail->next.load(order);

            if (tail != tail_.load(order)) continue;

            if (next) {
                tail_.compare_exchange_strong(tail, next, order);
            } else if (tail->next.compare_exchange_strong(
                           next, node, order)) {

                tail_.compare_exchange_strong(tail, node, order);

                return true;
            }
        }
    }

    bool try_pop(int& value, std::size_t slot) {
        Guard guard(hazardFor(slot));

        for (;;) {
            Node* head = guard.protect(head_);
            Node* tail = tail_.load(order);
            Node* next = head->next.load(order);

            guard.protectNext(next);

            if (head != head_.load(order)) continue;

            if (head == tail) {
                if (!next) return false;

                tail_.compare_exchange_strong(tail, next, order);

                continue;
            }

            if (!next) continue;

            const int result = next->value;

            if (head_.compare_exchange_strong(head, next, order)) {
                value = result;

                head->state.store(State::Retired, order);

                return true;
            }
        }
    }
};

} // namespace http_server
