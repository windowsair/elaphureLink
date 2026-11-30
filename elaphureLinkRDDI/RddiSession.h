#pragma once
#ifndef RDDI_SESSION_H
#define RDDI_SESSION_H

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

class ElaphureLinkRDDIContext;

struct RddiSession {
    explicit RddiSession(ElaphureLinkRDDIContext *context = nullptr)
        : ctx(context)
    {
    }

    ElaphureLinkRDDIContext *ctx = nullptr;
};

class RddiSessionTable
{
    public:
    RDDIHandle open(ElaphureLinkRDDIContext *ctx)
    {
        if (ctx == nullptr) {
            return 0;
        }

        std::lock_guard<std::mutex> lock(mutex_);

        for (const auto &session : slots_) {
            if (session && session->ctx == ctx) {
                return 0; // already open
            }
        }

        slots_.push_back(std::make_unique<RddiSession>(ctx));
        return static_cast<RDDIHandle>(slots_.size()); // index + 1
    }

    bool close(RDDIHandle handle)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        const size_t index = index_of(handle);
        if (index == kInvalidIndex) {
            return false;
        }

        slots_[index].reset();
        return true;
    }

    RddiSession *resolve(RDDIHandle handle)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        const size_t index = index_of(handle);
        return index == kInvalidIndex ? nullptr : slots_[index].get();
    }

    private:
    static constexpr size_t kInvalidIndex = static_cast<size_t>(-1);

    size_t index_of(RDDIHandle handle) const
    {
        if (handle <= 0) {
            return kInvalidIndex;
        }

        const size_t index = static_cast<size_t>(handle) - 1;
        if (index >= slots_.size() || !slots_[index]) {
            return kInvalidIndex;
        }
        return index;
    }

    std::mutex                                mutex_;
    std::vector<std::unique_ptr<RddiSession>> slots_;
};

inline RddiSessionTable &rddi_session_table()
{
    static RddiSessionTable table;
    return table;
}

inline ElaphureLinkRDDIContext *to_rddi_ctx(RDDIHandle handle)
{
    RddiSession *session = rddi_session_table().resolve(handle);
    return session != nullptr ? session->ctx : nullptr;
}

#endif
