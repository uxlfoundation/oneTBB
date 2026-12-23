# Simplifying Key-Matching `join_node` Construction

## Introduction

A `join_node` that uses the `key_matching<K>` policy requires one function object per input port.
Each function object extracts the key of type `K` from the messages that arrive at its port. These
function objects are often identical, which causes two kinds of redundancy:

- **Within a single node.** A join with N ports needs N function objects at construction, even when
  all of them are the same. A 10-port join needs 10 function objects.
- **Across nodes.** If a graph passes the same message types to several joins, each join must
  restate the key function for each of its ports.

The experimental RFC
[Type-specified message keys for join_node](../../experimental/flow_graph_msg_keys/README.md)
uses the following graph as an example. Two `queue_node` objects, `q0` and `q1`, feed a
key-matching `join_node` named `j`, which feeds a `queue_node` named `q3`:

![Queue nodes q0 and q1 feed a key-matching join_node j, which feeds queue node q3](JoinGraph.png)

```cpp
struct msg_t { int k; int v; };   // k is the key

tbb::flow::join_node<std::tuple<msg_t, msg_t>, tbb::flow::key_matching<int>>
    j{g, [](const msg_t& m) { return m.k; }, [](const msg_t& m) { return m.k; }};
```

The same lambda expression is written once for each port.

### The 2015 Preview Feature

The *type-specified message keys* preview feature first appeared in 2015 to address both kinds of
redundancy. It is enabled by `TBB_PREVIEW_FLOW_GRAPH_FEATURES` and adds a `join_node(graph&)`
constructor to the `key_matching` specialization. A node constructed this way obtains the key of
each message by calling `key_from_message<K>(msg)`. The default implementation of that function
returns `msg.key()`, and users can replace it for their types with an overload found by
argument-dependent lookup (ADL):

```cpp
#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1
#include <oneapi/tbb/flow_graph.h>

struct msg_t {
    int k;
    int v;
    int key() const { return k; }   // called by the default key_from_message
};

tbb::flow::join_node<std::tuple<msg_t, msg_t>, tbb::flow::key_matching<int>> j{g};
```

Before the feature can move to fully supported, the exit criteria of the experimental RFC call for
modernizing the approach: "Is an optional `key()` member function and ADL of `key_from_message`
still the best approach for simplification? Consider alternatives."

This RFC evaluates the alternatives and proposes the following:

1. Deprecate the type-specified message keys preview feature, and remove it in the next major
   release.
2. Add a `join_node` constructor that takes a single function object used for all input ports, as
   a fully supported feature.
3. Collect feedback from users on whether a type-based option or a constructor that takes several
   function objects is needed. Either can be added later, in addition to the single function
   object constructor.

## Proposal

### Options Considered

- **Option 1: Remove the preview feature and do nothing to replace it.** Users continue to pass one
  function object per port.
- **Option group 2: Find the best type-based alternative.** The key is associated with the message
  type, so that a join needs no key function at all. Candidates include the 2015 approach (a
  `key()` member function and an ADL-found `key_from_message`) with or without fixes, a
  customization point object (CPO), `tag_invoke`, and a traits class.
- **Option 3: Remove the preview feature and add a constructor that takes a single function
  object.** The same function object is used for all ports.
- **Option 4: Remove the preview feature and add a constructor that takes several function
  objects.** The constructor accepts more than one but fewer than the number of ports, and the
  implementation selects the first or best matching function for each port.

These can also be combined:

- Remove the preview feature, monitor for negative feedback, and implement one of the options if needed.
- Keep or remove the preview feature, and productize an alternative.
- Add the single function object constructor first, and then collect feedback about adding other
  approaches.

### Comparison of the Options

The examples in this section use the following message types, each of which carries an
`int order_id`. They also assume `using namespace tbb::flow;`.

```cpp
struct Order    { int order_id; /* ... */ };
struct Invoice  { int order_id; /* ... */ };
struct Shipment { int order_id; /* ... */ };
struct Payment  { int order_id; /* ... */ };
```

#### Use Case 1: The Same Function Repeated for Each Port

This join matches an order with its documents by the order ID. Without the preview feature
(Option 1), each port needs its own function object:

```cpp
// One order and its documents, matched on the order id
join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g,
    [](const auto& m) { return m.order_id; },   // Order
    [](const auto& m) { return m.order_id; },   // Invoice
    [](const auto& m) { return m.order_id; },   // Shipment
    [](const auto& m) { return m.order_id; });  // Payment
```

A named lambda is shorter, but it is still passed once per port. Class template argument deduction
(CTAD) with pointers to members, which the node calls through `std::invoke`, also needs one
argument per port:

```cpp
// Named lambda: shorter, but still passed once per port
auto key = [](const auto& m) { return m.order_id; };
join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g, key, key, key, key);

// C++17 CTAD and std::invoke of a pointer to member: still one key per port
join_node complete(g, &Order::order_id, &Invoice::order_id,
                      &Shipment::order_id, &Payment::order_id);
```

With the 2015 preview feature (Option group 2), each message type provides a `key()` member
function, and the join is constructed from the graph alone:

```cpp
#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1   // before the include
using namespace tbb::flow;

struct Order {
    int order_id;
    int key() const { return order_id; }
};
// ... the same key() in Invoice, Shipment, and Payment

join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g);   // the default calls m.key()
```

If a message type already has a `key()` member function that returns something else, the user can
override it with a `key_from_message` function template in the namespace of the message type:

```cpp
#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1   // before the include
using namespace tbb::flow;

struct Order {
    int order_id;
    int doc_no;
    int key() const { return doc_no; }   // a key, but not the one this join needs
};
// ... Invoice, Shipment, and Payment have the same shape

template <typename K>
K key_from_message(const Order& m) { return m.order_id; }
// ... the same template for Invoice, Shipment, and Payment

join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g);   // joins on order_id
```

Productizing the preview feature as it is would need more work, because this override is brittle.
The library calls `key_from_message<K>(t)` with an explicit template argument. ADL finds a
non-template overload, but it can't be called with a template argument. The library then falls back
to the default, which calls `key()`, without a diagnostic:

```cpp
#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1   // before the include
using namespace tbb::flow;

struct Order {
    int order_id;
    int doc_no;
    int key() const { return doc_no; }   // a key, but not the one this join needs
};
// ... Invoice, Shipment, and Payment have the same shape

// Ignored: not a template, so the library's call key_from_message<K>(t) can't use it,
// and the default, which calls key(), is used instead, silently
int key_from_message(const Order& m) { return m.order_id; }
// ... the same function for Invoice, Shipment, and Payment

join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g);   // joins on doc_no!
```

With the proposed constructor (Option 3), the key function is written once for all ports:

```cpp
// Proposed: the key once, for all ports
join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g, [](const auto& m) { return m.order_id; });

// Or, if it is named:
auto key = [](const auto& m) { return m.order_id; };
join_node<std::tuple<Order, Invoice, Shipment, Payment>,
          key_matching<int>> complete(g, key);
```

#### Use Case 2: Many Join Nodes with the Same Types

If several joins take the same message types, Option 1 restates the key functions in every join:

```cpp
// Each message type carries an int order_id
join_node<std::tuple<Order, Invoice>, key_matching<int>>
    billing(g,    [](const Order& o)    { return o.order_id; },
                  [](const Invoice& i)  { return i.order_id; });

join_node<std::tuple<Order, Shipment>, key_matching<int>>
    shipping(g,   [](const Order& o)    { return o.order_id; },
                  [](const Shipment& s) { return s.order_id; });

join_node<std::tuple<Order, Payment>, key_matching<int>>
    settlement(g, [](const Order& o)    { return o.order_id; },
                  [](const Payment& p)  { return p.order_id; });

// ... and again in every other join that takes an Order
```

A named function object, which works today, defines the key logic once, but it is still passed at
every port. The C++17 CTAD form repeats the pointers to members in every join:

```cpp
// Named once (works today), but still passed at every port
struct order_key {
    int operator()(const Order& m)    const { return m.order_id; }
    int operator()(const Invoice& m)  const { return m.order_id; }
    int operator()(const Shipment& m) const { return m.order_id; }
    int operator()(const Payment& m)  const { return m.order_id; }
};

join_node<std::tuple<Order, Invoice>, key_matching<int>>
    billing(g,  order_key{}, order_key{});
join_node<std::tuple<Order, Shipment>, key_matching<int>>
    shipping(g, order_key{}, order_key{});
// ... and again at every port of every other join

// C++17 CTAD and std::invoke
join_node billing(g,    &Order::order_id, &Invoice::order_id);
join_node shipping(g,   &Order::order_id, &Shipment::order_id);
join_node settlement(g, &Order::order_id, &Payment::order_id);
// ... and &Order::order_id again in every other join
```

A type-based approach (Option group 2) defines the key once for each type, and nothing is needed at
the joins:

```cpp
#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1   // before the include
using namespace tbb::flow;

struct Order {
    int order_id;   // ...
    int key() const { return order_id; }
};
// ... the same key() in Invoice, Shipment, and Payment

join_node<std::tuple<Order, Invoice>, key_matching<int>>  billing(g);
join_node<std::tuple<Order, Shipment>, key_matching<int>> shipping(g);
join_node<std::tuple<Order, Payment>, key_matching<int>>  settlement(g);
// ... and every other join over these types
```

With Option 3, the same named function object is passed once per join:

```cpp
// Proposed: the same function object, once per join
join_node<std::tuple<Order, Invoice>, key_matching<int>>  billing(g, order_key{});
join_node<std::tuple<Order, Shipment>, key_matching<int>> shipping(g, order_key{});
join_node<std::tuple<Order, Payment>, key_matching<int>>  settlement(g, order_key{});
```

The type-based approach is the least verbose here, and Option 3 is close: the key logic is defined
once and passed once per join. With Option 3, the key remains a property of the join rather than of
the message type. A type-based approach provides one key per message type for a given key type, so
a join that must match an `Order` on a different field still needs function objects.

#### Use Case 3: Ports That Need Different Key Logic

Sometimes the key is extracted differently for different port types. In the following example, two
ports receive plain `int` keys, and the third receives a `std::tuple<int, float>` whose first
element is the key. With Option 3, one generic lambda can dispatch on the message type:

```cpp
using integral_input = int;
using tuple_input = std::tuple<int, float>;

// C++17: one generic lambda that dispatches with if constexpr
join_node<std::tuple<integral_input, integral_input, tuple_input>,
          key_matching<int>>
    j(g, [](const auto& input) {
        if constexpr (std::is_same_v<std::decay_t<decltype(input)>, integral_input>) {
            return input;
        } else { // tuple
            return std::get<0>(input);
        }
    });
```

Option 4 would let the user pass one function for each distinct kind of key logic. The
implementation would select the first or best matching function from the provided set for each
port:

```cpp
// Option 4 (not proposed): two functions for three ports
join_node<std::tuple<integral_input, integral_input, tuple_input>,
          key_matching<int>>
    j(g, [](const integral_input& input) { return input; },
         [](const tuple_input& tuple) { return std::get<0>(tuple); });
```

The single function object constructor already supports this style. Users can combine the functions
into an overload set, and standard C++ overload resolution then selects the function for each port:

```cpp
// C++17 overload set (the deduction guide is not needed in C++20)
template <typename... Fs> struct overloaded : Fs... { using Fs::operator()...; };
template <typename... Fs> overloaded(Fs...) -> overloaded<Fs...>;

join_node<std::tuple<integral_input, integral_input, tuple_input>,
          key_matching<int>>
    j(g, overloaded{[](const integral_input& input) { return input; },
                    [](const tuple_input& tuple) { return std::get<0>(tuple); }});
```

Before C++17, a function object with one `operator()` per message type, such as `order_key` above,
serves the same purpose. A dedicated Option 4 constructor would also need its own rules for
selecting a function: first match or best match, ambiguity, and implicit conversions. In addition,
the existing constructor already gives a list of exactly N function objects a positional meaning,
which is why Option 4 accepts fewer than N. The meaning of an argument list would therefore depend
on the number of ports.

The 2015 preview feature can't express this example at all. A `key()` member function can't be
added to `int` or `std::tuple<int, float>`, and neither type has a user-owned namespace in which ADL
could find a `key_from_message` overload.

#### Summary of Trade-offs

| | Option 1: no replacement | Option group 2: type-based | Option 3: single function object | Option 4: several function objects |
|---|---|---|---|---|
| Function objects passed to one N-port join | N | None | 1 | One per distinct kind of key logic |
| Repetition across joins over the same types | At every port of every join | None: the key is defined once per type | One function object per join | One set of functions per join |
| Same type matched on different keys by different joins | Yes | No: function objects are still needed | Yes | Yes |
| Message types that the user can't change, such as `int` or `std::tuple` | Yes | Not with a member function or ADL | Yes | Yes |
| New library rules | None | A new customization point | None | Rules for selecting a function per port |
| Main drawback | Leaves the redundancy in place | Lookup pitfalls in the 2015 version; one key per type | Mixed port types need a generic or overloaded function object | The meaning of the arguments depends on the number of ports |
| API change | Removal only | Design and documentation of a new customization point | One constructor and its deduction guides | A variadic constructor with selection rules |

### Decision

After review of this analysis, the following was decided:

1. Deprecate the type-specified message keys preview feature.
2. Implement the single function object constructor (Option 3) and release it as a fully supported
   feature now, without a preview stage.
3. Collect feedback from users on whether a type-based option, such as the preview feature's
   approach, or a constructor that takes several function objects is needed. Options that users
   request can be added later, in addition to the single function object constructor.

The reasons for this decision are:

- Option 3 removes the per-port redundancy, and it reduces the cross-join redundancy to passing one
  named function object per join.
- It doesn't add a customization point, lookup rules, or selection rules. The key function is an
  ordinary function object that is invoked through `std::invoke`, as with the existing
  constructor.
- The key remains a property of the join, so different joins can match the same message type on
  different keys. It also works for message types that the user can't modify.
- Generic lambdas, function objects with several `operator()` overloads, and overload sets cover
  the Option 4 use case by using standard C++ rules.
- It is a small, additive change to the API, and it doesn't prevent adding a type-based option or
  a constructor that takes several function objects later.

Option 1 leaves the motivating problem unsolved. Option group 2 requires designing and documenting
a new customization point, and productizing the current mechanism as it is would make its lookup
pitfall permanent. Option 4 adds selection rules that are of unclear value while overload sets cover
its use case.

### Proposed API

#### Header

```cpp
#include <oneapi/tbb/flow_graph.h>
```

#### Syntax

```cpp
#define TBB_HAS_JOIN_NODE_SINGLE_KEY_FUNCTION 202xxx

namespace oneapi {
namespace tbb {
namespace flow {

    template <typename OutputTuple, typename K, typename KHash>
    class join_node<OutputTuple, key_matching<K, KHash>>
        : public graph_node, public sender<OutputTuple> {
    public:
        // Existing: one function object per input port
        template <typename B0, typename... BN>
        join_node(graph& g, B0 b0, BN... bn);

        // New: one function object for all input ports
        template <typename Body>
        join_node(graph& g, Body body);

        // Preview feature: Helper Functions for Expressing Graphs
        template <typename B0, typename... BN>
        join_node(decltype(follows(...)), B0 b0, BN... bn);    // existing
        template <typename B0, typename... BN>
        join_node(decltype(precedes(...)), B0 b0, BN... bn);   // existing
        template <typename Body>
        join_node(decltype(follows(...)), Body body);          // new
        template <typename Body>
        join_node(decltype(precedes(...)), Body body);         // new

        // Deprecated preview feature: Type-Specified Message Keys
        join_node(graph& g);

        // ... other members are unchanged
    };

} // namespace flow
} // namespace tbb
} // namespace oneapi
```

#### Semantics

```cpp
template <typename Body>
join_node(graph& g, Body body);
```

This constructor is available only in the `key_matching` specialization of `join_node`. It creates
a `join_node` that belongs to the graph `g`. Each input port `i` stores its own copy of `body` and
calls that copy with an argument of type `const std::tuple_element_t<i, OutputTuple>&` to obtain
the key of each message that it receives.

**Requirements:** `Body` must meet the `JoinNodeFunctionObject` requirements for every element type
of `OutputTuple`. Since C++17, `Body` can also be a pointer to a const member function that returns
`K`, or a pointer to a data member of type `K`, if every element type of `OutputTuple` has that
member.

As with the existing constructor, if C++20 concepts are available, this constructor participates
in overload resolution only if `Body` meets these requirements for every element type of
`OutputTuple`. If `OutputTuple` has a single element, this constructor and the existing constructor
are equivalent.

The caution for the existing constructor also applies: the function object must not throw. Its
copies are called concurrently, so it should be pure, take minimal time, and be non-blocking.

The `follows` and `precedes` overloads behave the same way, and they also create edges to or from
the given nodes, as the existing overloads do.

#### Deduction Guides

```cpp
// With the Helper Functions for Expressing Graphs preview feature
template <typename... Predecessors, typename Body>
join_node(/* follows(Predecessors...) */, Body)
    -> join_node<std::tuple<typename Predecessors::output_type...>, key_matching<output_t<Body>>>;

template <typename Successor, typename... Successors, typename Body>
join_node(/* precedes(Successor, Successors...) */, Body)
    -> join_node<typename Successor::input_type, key_matching<output_t<Body>>>;
```

`output_t` has the same meaning as in the existing deduction guide. With a `graph` argument, the
number of ports can't be deduced from a single function object. The existing deduction guide
therefore continues to deduce a one-port node from `join_node(g, body)`, and the template arguments
must be specified explicitly for more ports. With `follows` or `precedes`, the output tuple is
deduced from the node set.

#### Usage Examples

```cpp
struct msg_t { int k; int v; };
struct Stats { int image_id; float mean; };
struct Hits  { int image_id; int count; };

// C++11
tbb::flow::join_node<std::tuple<msg_t, msg_t>, tbb::flow::key_matching<int>>
    j{g, [](const msg_t& m) { return m.k; }};

// C++17 (std::invoke)
tbb::flow::join_node<std::tuple<msg_t, msg_t>, tbb::flow::key_matching<int>> jm{g, &msg_t::k};

// C++17 CTAD, with the Helper Functions for Expressing Graphs preview feature
tbb::flow::queue_node<msg_t> q0{g}, q1{g};
tbb::flow::join_node jf{tbb::flow::follows(q0, q1), &msg_t::k};
// deduces join_node<std::tuple<msg_t, msg_t>, key_matching<int>>

// Heterogeneous ports: a generic lambda (C++14), a function object with one operator()
// per type (C++11), or an overload set (C++17)
using J = tbb::flow::join_node<std::tuple<Stats, Hits>, tbb::flow::key_matching<int>>;
J j2{g, [](const auto& m) { return m.image_id; }};
```

### Deprecation and Removal of the Preview Feature

Preview features have no compatibility guarantee, and they can change or be removed without the
usual deprecation and removal process. This preview feature, however, has been available since
2015 and is old enough to appear stable. It is therefore deprecated first, removed in the next
major release, and accompanied by migration documentation:

- In the release that adds the new constructor, mark the preview `join_node(graph&)` constructor
  of the `key_matching` specialization as deprecated with `__TBB_DEPRECATED_MSG`. Also mark the
  `follows` and `precedes` constructor called without function objects, which delegates to the
  preview constructor. The message should point to the single function object constructor. The
  existing `TBB_SUPPRESS_DEPRECATED_MESSAGES` macro silences the warnings.
- Deprecate only these constructors, not the `TBB_PREVIEW_FLOW_GRAPH_FEATURES` macro. The macro
  also enables the Helper Functions for Expressing Graphs and `try_put_and_wait` preview features.
- Announce the deprecation in the release notes. Mark the preview feature's documentation as
  deprecated and add migration guidance. Update the experimental RFC to say that the feature is
  deprecated, with a link to this RFC.
- In the next major release, remove the constructors, `key_from_message`, `key_from_message_body`,
  and the `__TBB_PREVIEW_MESSAGE_BASED_KEY_MATCHING` macro, together with their tests and
  documentation. Move the experimental RFC to `rfcs/archived` and record the reason.

Migration is mechanical. The new constructor is available without a preview macro, and it accepts
a function object that calls the same member function or overload that the preview feature used:

```cpp
// Before: the preview feature calls m.key() for every port
#define TBB_PREVIEW_FLOW_GRAPH_FEATURES 1
// ...
join_node<std::tuple<Order, Invoice>, key_matching<int>> billing(g);

// After: one function object for every port, no preview macro required
join_node<std::tuple<Order, Invoice>, key_matching<int>>
    billing(g, [](const auto& m) { return m.key(); });
```

### Compatibility

- **API:** The new constructors are additions. Existing constructors keep their meaning, and for a
  one-port node the new constructor has the same meaning as the existing one.
- **ABI:** The change is header-only. No exported symbols change.
- **Preview users:** Code that uses the preview feature gets deprecation warnings, which can be
  suppressed, until the next major release removes the preview constructors. The removal is a
  source-level change for users of the preview feature only, and it doesn't affect ABI.
- **`tag_matching`:** `tag_matching` is an alias of `key_matching<tag_value>`, so the new
  constructor is also available for tag-matching joins.
- **Deduction guides:** The new guides apply only with the `follows` and `precedes` preview
  helpers, and they must not change the types deduced for existing code.

### Performance

No performance impact is expected. Each port stores its copy of the function object in the same
per-port wrapper that the existing constructor uses. The per-message cost of computing a key is
therefore the same as passing N identical function objects today.

### Documentation

- The `join_node` reference page: document the new constructors and deduction guides. Also correct
  the `key_matching` synopsis, which lists `explicit join_node( graph &g )` in addition to the
  preview constructor. The implementation provides `join_node(graph&)` for `key_matching` only with
  the preview feature.
- The preview features page and the *Type-specified message keys for join_node* page: mark the
  feature as deprecated and add migration guidance.
- The Developer Guide pages on CTAD and `std::invoke` in the flow graph: add the single function
  object forms.
- The release notes: announce the new constructor and the deprecation, and later the removal.

## Open Questions that Can be Address as Needed

The decision leaves the following questions open for user feedback:

1. Is a type-based option still needed, for example for message types that have a single natural
   key and are joined in many places? If so, should it be the 2015 mechanism with its lookup
   pitfall fixed, or a different mechanism, such as a customization point object or a traits class?
2. Is a constructor that takes several function objects needed? Or are generic lambdas, function
   objects with several `operator()` overloads, and overload sets passed to the single function
   object constructor sufficient?
