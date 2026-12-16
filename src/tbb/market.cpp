/*
    Copyright (c) 2005-2023 Intel Corporation

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

#include "arena.h"
#include "market.h"

#include <algorithm> // std::find

namespace tbb {
namespace detail {
namespace r1 {


class tbb_permit_manager_client : public pm_client {
public:
    tbb_permit_manager_client(arena& a) : pm_client(a) {}

    void register_thread() override {}

    void unregister_thread() override {}

    void set_allotment(unsigned allotment) {
        my_arena.set_allotment(allotment);
    }
};

//------------------------------------------------------------------------
// market
//------------------------------------------------------------------------

market::market(unsigned workers_soft_limit)
    : my_num_workers_soft_limit(workers_soft_limit)
{}

pm_client* market::create_client(arena& a) {
    return new (cache_aligned_allocate(sizeof(tbb_permit_manager_client))) tbb_permit_manager_client(a);
}

void market::register_client(pm_client* c, d1::constraints&) {
    mutex_type::scoped_lock lock(my_mutex);
    my_clients[c->priority_level()].push_back(c);
}

void market::unregister_and_destroy_client(pm_client& c) {
    {
        mutex_type::scoped_lock lock(my_mutex);
        auto& clients = my_clients[c.priority_level()];
        auto it = std::find(clients.begin(), clients.end(), &c);
        __TBB_ASSERT(it != clients.end(), "Destroying of an unregistered client");
        clients.erase(it);
    }

    auto client = static_cast<tbb_permit_manager_client*>(&c);
    client->~tbb_permit_manager_client();
    cache_aligned_deallocate(client);
}

void market::update_allotment() {
    const bool mandatory_only = my_num_workers_soft_limit == 0;
    const int effective_limit = mandatory_only && my_mandatory_num_requested > 0
        ? 1 : my_num_workers_soft_limit;

    int remaining_workers = min(my_total_demand, effective_limit);
    __TBB_ASSERT(remaining_workers >= 0, nullptr);

    bool is_top_priority = true;
    // Lower level means higher priority
    for (unsigned level = 0; level < num_priority_levels; ++level) {
        const int priority_level_demand = my_priority_level_demand[level];
        const int available = min(priority_level_demand, remaining_workers);
        int carry = 0;

        auto& clients = my_clients[level];
        // Serve newly registered clients first.
        for (auto it = clients.rbegin(); it != clients.rend(); ++it) {
            auto& client = static_cast<tbb_permit_manager_client&>(**it);
            const int requested = client.max_requested_workers();
            if (requested == 0) {
                client.set_allotment(0);
                continue;
            }

            int allotted;
            if (mandatory_only) {
                allotted = client.min_requested_workers() > 0 && remaining_workers > 0 ? 1 : 0;
            } else if (available == priority_level_demand) {
                allotted = requested;
            } else {
                const int share = requested * available + carry;
                allotted = share / priority_level_demand;
                carry = share % priority_level_demand;
            }

            __TBB_ASSERT(allotted <= requested, nullptr);
            client.set_allotment(allotted);
            client.set_top_priority(is_top_priority);
            remaining_workers -= allotted;
        }

        __TBB_ASSERT(carry == 0, nullptr);
        if (priority_level_demand > 0) {
            is_top_priority = false;
        }
    }
    __TBB_ASSERT(remaining_workers == 0, nullptr);
}

void market::set_active_num_workers(int soft_limit) {
    mutex_type::scoped_lock lock(my_mutex);
    if (my_num_workers_soft_limit != soft_limit) {
        my_num_workers_soft_limit = soft_limit;
        update_allotment();
    }
}

void market::adjust_demand(pm_client& c, int mandatory_delta, int workers_delta, int /*ignored*/) {
    __TBB_ASSERT(-1 <= mandatory_delta && mandatory_delta <= 1, nullptr);

    int delta{};
    {
        mutex_type::scoped_lock lock(my_mutex);
        // Update client's state
        delta = c.update_request(mandatory_delta, workers_delta);

        // Update market's state
        my_total_demand += delta;
        my_priority_level_demand[c.priority_level()] += delta;
        my_mandatory_num_requested += mandatory_delta;

        if (delta || (mandatory_delta && my_num_workers_soft_limit == 0))
            update_allotment();
    }

    notify_thread_request(delta);
}

} // namespace r1
} // namespace detail
} // namespace tbb
