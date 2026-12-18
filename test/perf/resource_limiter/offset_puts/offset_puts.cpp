/*
    Copyright (c) 2026 UXL Foundation Contributors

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

#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1
#include <tbb/flow_graph.h>
#include <tbb/tick_count.h>
#include "resource_common.h"
#include <iostream>
#include <fstream>

#ifndef USE_TRACE
#define USE_TRACE 1
#endif

// The capture list of a node body: everything by value, plus the trace collector
// `tc` by reference when tracing is compiled in. Without tracing there is no `tc`
// to capture.
#if USE_TRACE > 0
#include "trace_collector.h"
#define TRACE_CAPTURE =, &active_messages, &tc
#else
#define TRACE_CAPTURE =, &active_messages
#endif

int g_num_inputs = 100;
int g_head_start = 50;

enum put_pattern {
    OFFSET_PUTS,
    PUTS,
    OFFSET_PUTS_WITH_HEAD_START
};

void run_puts_using_joins(put_pattern pattern=OFFSET_PUTS) {
    std::atomic<int> active_messages{0};
#if USE_TRACE > 0
    const char *json_name = pattern == OFFSET_PUTS ? "offset_puts_joins.json"
               : pattern == OFFSET_PUTS_WITH_HEAD_START ? "offset_puts_with_head_start_joins.json" : "puts_joins.json";
    TraceCollector tc(json_name, /*pid=*/200, /*category=*/"join_puts");
    tc.add_thread_name(1, "consumer_of_a");
    tc.add_thread_name(2, "consumer_of_b");
    tc.add_thread_name(3, "consumer_of_a_and_b");
    std::ofstream csv_file(pattern == OFFSET_PUTS ? "offset_puts_joins.csv"
               : pattern == OFFSET_PUTS_WITH_HEAD_START ? "offset_puts_with_head_start_joins.csv" : "puts_joins.csv");
#endif

    // The time for the single consumers is long_duration
    double long_duration = 10000;

    // The time for the consumer that requires both resources is short_duration
    double short_duration = 1000;

    tbb::flow::graph g;

    counting_resource resource_a;
    counting_resource resource_b;

    // use resource_limiter
    tbb::flow::buffer_node<counting_resource *> buffer_a{g};
    buffer_a.try_put(&resource_a);
    tbb::flow::buffer_node<counting_resource *> buffer_b{g};
    buffer_b.try_put(&resource_b);

    using tuple_1_type = std::tuple<int, counting_resource*>;
    using tuple_2_type = std::tuple<int, counting_resource*, counting_resource*>;

    using single_consumer_type = resource_composite_node<tuple_1_type>;
    using double_consumer_type = resource_composite_node<tuple_2_type>;

    // Each traced scope ends before the body hands its resources back, matching
    // resource_limited_node, which releases them only after the body returns.
    // Otherwise the next holder could start before this event closes.
    single_consumer_type consumer_of_a(g, 1,
        [TRACE_CAPTURE](const tuple_1_type& input_tuple,
            typename single_consumer_type::body_ports_type& ports) {
        //const char *node_name = "consumer_of_a";
        int input = std::get<0>(input_tuple);
        counting_resource* resource = std::get<1>(input_tuple);
        {
        #if USE_TRACE > 0
            ScopedTraceEvent ev(tc, "consumer_of_a", 1);
        #endif
            resource->use();
            busy_wait_us(long_duration);
            std::get<0>(ports).try_put(input); // return the input to the first port
            active_messages.fetch_sub(1);
        }
        std::get<1>(ports).try_put(resource); // return the resource
    });
    tbb::flow::make_edge(buffer_a, tbb::flow::input_port<1>(consumer_of_a));
    tbb::flow::make_edge(tbb::flow::output_port<1>(consumer_of_a), buffer_a);

    single_consumer_type consumer_of_b(g, 1,
        [TRACE_CAPTURE](const tuple_1_type& input_tuple,
            typename single_consumer_type::body_ports_type& ports) {
        //const char *node_name = "consumer_of_b";
        int input = std::get<0>(input_tuple);
        counting_resource* resource = std::get<1>(input_tuple);
        {
        #if USE_TRACE > 0
            ScopedTraceEvent ev(tc, "consumer_of_b", 2);
        #endif
            resource->use();
            busy_wait_us(long_duration);
            std::get<0>(ports).try_put(input); // return the input to the first port
            active_messages.fetch_sub(1);
        }
        std::get<1>(ports).try_put(resource); // return the resource
    });
    tbb::flow::make_edge(buffer_b, tbb::flow::input_port<1>(consumer_of_b));
    tbb::flow::make_edge(tbb::flow::output_port<1>(consumer_of_b), buffer_b);

    double_consumer_type consumer_of_a_and_b(g, 1,
        [TRACE_CAPTURE](const tuple_2_type& input_tuple,
            typename double_consumer_type::body_ports_type& ports) {
        int input = std::get<0>(input_tuple);
        counting_resource* resource_a = std::get<1>(input_tuple);
        counting_resource* resource_b = std::get<2>(input_tuple);
        {
        #if USE_TRACE > 0
            ScopedTraceEvent ev(tc, "consumer_of_a_and_b", 3);
        #endif
            resource_a->use();
            resource_b->use();
            busy_wait_us(short_duration);
            std::get<0>(ports).try_put(input); // return the input to the first port
            active_messages.fetch_sub(1);
        }
        std::get<1>(ports).try_put(resource_a); // return the resource
        std::get<2>(ports).try_put(resource_b); // return the resource
    });
    tbb::flow::make_edge(buffer_a, tbb::flow::input_port<1>(consumer_of_a_and_b));
    tbb::flow::make_edge(buffer_b, tbb::flow::input_port<2>(consumer_of_a_and_b));
    tbb::flow::make_edge(tbb::flow::output_port<1>(consumer_of_a_and_b), buffer_a);
    tbb::flow::make_edge(tbb::flow::output_port<2>(consumer_of_a_and_b), buffer_b);

#if USE_TRACE > 0
    csv_file << "join iteration, active messages" << std::endl;
#endif

    tbb::tick_count start_time = tbb::tick_count::now();
    if (pattern == OFFSET_PUTS || pattern == OFFSET_PUTS_WITH_HEAD_START) {
        if (pattern == OFFSET_PUTS_WITH_HEAD_START) {
            for (int i = 0; i < g_head_start; ++i) {
                active_messages.fetch_add(1);
                tbb::flow::input_port<0>(consumer_of_a_and_b).try_put(/*head start*/ -1 - i);
            }
            g.wait_for_all();
            start_time = tbb::tick_count::now();
        }

        for (int i = 0; i < g_num_inputs; ++i) {
            // the gap on the return cycle for each is long_duration + short_duration
            // And this is the maximum rate support by structure
#if USE_TRACE > 0
            csv_file << i << ", " << active_messages.load() << std::endl;
#endif
            active_messages.fetch_add(1);
            tbb::flow::input_port<0>(consumer_of_a).try_put(i);
            busy_wait_us(long_duration/2);

            active_messages.fetch_add(1);
            tbb::flow::input_port<0>(consumer_of_b).try_put(i);
            busy_wait_us(long_duration/2);

            active_messages.fetch_add(1);
            tbb::flow::input_port<0>(consumer_of_a_and_b).try_put(i);
            busy_wait_us(short_duration);
        }
    } else {
        for (int i = 0; i < g_num_inputs; ++i) {
#if USE_TRACE > 0
            csv_file << i << ", " << active_messages.load() << std::endl;
#endif
            active_messages.fetch_add(1);
            tbb::flow::input_port<0>(consumer_of_a).try_put(i);
            active_messages.fetch_add(1);
            tbb::flow::input_port<0>(consumer_of_b).try_put(i);
            active_messages.fetch_add(1);
            tbb::flow::input_port<0>(consumer_of_a_and_b).try_put(i);
            busy_wait_us(long_duration + short_duration);
        }
    }
    g.wait_for_all();
    tbb::tick_count end_time = tbb::tick_count::now();
#if USE_TRACE > 0
    csv_file << "total time (us), " << (end_time - start_time).seconds() * 1e6 << std::endl;
#else
    std::cout << "Elapsed time: " << (end_time - start_time).seconds() << " seconds" << std::endl;
#endif
}

void run_puts_using_limited_resources(put_pattern pattern=OFFSET_PUTS) {
    std::atomic<int> active_messages{0};
#if USE_TRACE > 0
    const char *json_name = pattern == OFFSET_PUTS ? "offset_puts_limited.json"
               : pattern == OFFSET_PUTS_WITH_HEAD_START ? "offset_puts_with_head_start_limited.json" : "puts_limited.json";
    TraceCollector tc(json_name, /*pid=*/100, /*category=*/"limited_puts");
    tc.add_thread_name(1, "consumer_of_a");
    tc.add_thread_name(2, "consumer_of_b");
    tc.add_thread_name(3, "consumer_of_a_and_b");
    std::ofstream csv_file(pattern == OFFSET_PUTS ? "offset_puts_limited.csv"
               : pattern == OFFSET_PUTS_WITH_HEAD_START ? "offset_puts_with_head_start_limited.csv" : "puts_limited.csv");
#endif

    // The time for the single consumers is long_duration
    double long_duration = 10000;

    // The time for the consumer that requires both resources is short_duration
    double short_duration = 1000;

    tbb::flow::graph g;

    counting_resource resource_a;
    counting_resource resource_b;

    // use buffer node
    // Each limiter holds one handle -- a pointer to its resource, as in the
    // join version -- so a counting_resource is never copied.
    tbb::flow::resource_limiter<counting_resource*> rl_a{&resource_a};
    tbb::flow::resource_limiter<counting_resource*> rl_b{&resource_b};

    using node_type = tbb::flow::resource_limited_node<int, std::tuple<int>>;

    node_type consumer_of_a(g, 1, std::tie(rl_a),
        [TRACE_CAPTURE](const int& input, typename node_type::output_ports_type& ports,
            counting_resource*& a) {
    #if USE_TRACE > 0
        ScopedTraceEvent ev(tc, "consumer_of_a", 1);
    #endif
        a->use();
        busy_wait_us(long_duration);
        std::get<0>(ports).try_put(input);
        active_messages.fetch_sub(1);
    });

    node_type consumer_of_b(g, 1, std::tie(rl_b),
        [TRACE_CAPTURE](const int& input, typename node_type::output_ports_type& ports,
            counting_resource*& b) {
    #if USE_TRACE > 0
        ScopedTraceEvent ev(tc, "consumer_of_b", 2);
    #endif
        b->use();
        busy_wait_us(long_duration);
        std::get<0>(ports).try_put(input);
        active_messages.fetch_sub(1);
    });

    node_type consumer_of_a_and_b(g, 1, std::tie(rl_a, rl_b),
        [TRACE_CAPTURE](const int& input, typename node_type::output_ports_type& ports,
            counting_resource*& a, counting_resource*& b) {
    #if USE_TRACE > 0
        ScopedTraceEvent ev(tc, "consumer_of_a_and_b", 3);
    #endif
        a->use();
        b->use();
        busy_wait_us(short_duration);
        std::get<0>(ports).try_put(input); // return the input to the first port
        active_messages.fetch_sub(1);
    });

#if USE_TRACE > 0
    csv_file << "offset puts iteration, active messages" << std::endl;
#endif
    tbb::tick_count start_time = tbb::tick_count::now();
    if (pattern == OFFSET_PUTS || pattern == OFFSET_PUTS_WITH_HEAD_START) {
        if (pattern == OFFSET_PUTS_WITH_HEAD_START) {
            for (int i = 0; i < g_head_start; ++i) {
                active_messages.fetch_add(1);
                consumer_of_a_and_b.try_put(/*head start*/ -1 - i);
            }
            g.wait_for_all();
            start_time = tbb::tick_count::now();
        }

        for (int i = 0; i < g_num_inputs; ++i) {
#if USE_TRACE > 0
            csv_file << i << ", " << active_messages.load() << std::endl;
#endif
            active_messages.fetch_add(1);
            consumer_of_a.try_put(i);
            busy_wait_us(long_duration/2);

            active_messages.fetch_add(1);
            consumer_of_b.try_put(i);
            busy_wait_us(long_duration/2);

            active_messages.fetch_add(1);
            consumer_of_a_and_b.try_put(i);
            busy_wait_us(short_duration);
        }
    } else {
        for (int i = 0; i < g_num_inputs; ++i) {
#if USE_TRACE > 0
            csv_file << i << ", " << active_messages.load() << std::endl;
#endif
            active_messages.fetch_add(1);
            consumer_of_a.try_put(i);
            active_messages.fetch_add(1);
            consumer_of_b.try_put(i);
            active_messages.fetch_add(1);
            consumer_of_a_and_b.try_put(i);
            busy_wait_us(long_duration + short_duration);
        }
    }
    g.wait_for_all();
    tbb::tick_count end_time = tbb::tick_count::now();
#if USE_TRACE > 0
    csv_file << "total time (us), " << (end_time - start_time).seconds() * 1e6 << std::endl;
#else
    std::cout << "Elapsed time: " << (end_time - start_time).seconds() << " seconds" << std::endl;
#endif
}

int main() {
    run_puts_using_joins(PUTS);
    run_puts_using_joins(OFFSET_PUTS);
    run_puts_using_joins(OFFSET_PUTS_WITH_HEAD_START);
    run_puts_using_limited_resources(PUTS);
    run_puts_using_limited_resources(OFFSET_PUTS);
    run_puts_using_limited_resources(OFFSET_PUTS_WITH_HEAD_START);
    return 0;
}

