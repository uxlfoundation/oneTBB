.. SPDX-FileCopyrightText: 2019-2020 Intel Corporation
.. SPDX-FileCopyrightText: 2026 UXL Foundation Contributors
..
.. SPDX-License-Identifier: CC-BY-4.0

===========================
Concurrently safe modifiers
===========================

All member functions in this section can be performed concurrently with each other,
lookup methods and while traversing the container.

Emplacing elements
------------------

    .. code:: cpp

        template <typename... Args>
        std::pair<iterator, bool> emplace( Args&&... args );

    Attempts to insert an element constructed in-place from ``args`` into the container.

    **Returns**: ``std::pair<iterator, bool>`` where ``iterator`` points to the inserted element
    or to an existing element with equal key. Boolean value is ``true`` if insertion took place;
    ``false``, otherwise.

    **Requirements**: the type ``value_type`` must meet the ``EmplaceConstructible`` requirements
    from the [container.requirements] ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        template <typename... Args>
        iterator emplace_hint( const_iterator hint, Args&&... args );

    Attempts to insert an element constructed in-place from ``args`` into the container.

    Optionally uses the parameter ``hint`` as a suggestion to where the node should be placed.

    **Returns**: an ``iterator`` to the inserted element or to an existing element with equal key.

    **Requirements**: the type ``value_type`` must meet the ``EmplaceConstructible`` requirements
    from the [container.requirements] ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        template <typename... Args>
        std::pair<iterator, bool> try_emplace( const key_type& key, Args&&... args );

        template <typename... Args>
        std::pair<iterator, bool> try_emplace( key_type&& key, Args&&... args );

    If the container has no element with the key equivalent to ``key``, inserts an element
    whose key is constructed from ``key`` or ``std::move(key)`` and whose mapped value is
    constructed in-place from ``args``.

    If the search finds an element with an equivalent key, no element is constructed and
    ``key`` and ``args`` are not moved from. If another thread inserts such an element after
    the search, the call inserts nothing, and ``key`` and ``args`` may have been moved from.

    **Returns**: ``std::pair<iterator, bool>`` where ``iterator`` points to the inserted element
    or to an existing element with equal key. Boolean value is ``true`` if insertion took place;
    ``false``, otherwise.

    **Requirements**: the type ``value_type`` must meet the ``EmplaceConstructible`` requirements
    from the [container.requirements] ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        template <typename K, typename... Args>
        std::pair<iterator, bool> try_emplace( K&& key, Args&&... args );

    If the container has no element with the key equivalent to ``key``, inserts an element
    whose key is constructed from ``std::forward<K>(key)`` and whose mapped value is
    constructed in-place from ``args``.

    If the search finds an element with an equivalent key, no element is constructed and
    ``key`` and ``args`` are not moved from. If another thread inserts such an element after
    the search, the call inserts nothing, and ``key`` and ``args`` may have been moved from.

    **Returns**: ``std::pair<iterator, bool>`` where ``iterator`` points to the inserted element
    or to an existing element with equal key. Boolean value is ``true`` if insertion took place;
    ``false``, otherwise.

    This overload only participates in overload resolution if qualified-id
    ``hasher::transparent_key_equal`` is valid and denotes a type, and
    ``std::is_constructible<key_type, K&&>::value`` is ``true``.

    **Requirements**: the type ``value_type`` must meet the ``EmplaceConstructible`` requirements
    from the [container.requirements] ISO C++ Standard section.

Inserting values
----------------

    .. code:: cpp

        std::pair<iterator, bool> insert( const value_type& value );

    Attempts to insert ``value`` into the container.

    **Returns**: ``std::pair<iterator, bool>``, where ``iterator`` points to the inserted element
    or to an existing element with equal key. Boolean value is ``true`` if insertion took place;
    ``false``, otherwise.

    **Requirements**: the type ``value_type`` must meet the ``CopyInsertable`` requirements from
    the [container.requirements] ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        iterator insert( const_iterator hint, const value_type& value );

    Attempts to insert ``value`` into the container.

    Optionally uses the parameter ``hint`` as a suggestion to where the element should be placed.

    **Returns**: an ``iterator`` to the inserted element or to an existing element with equal key.

    **Requirements**: the type ``value_type`` must meet the ``CopyInsertable`` requirements from
    the [container.requirements] ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        template <typename P>
        std::pair<iterator, bool> insert( P&& value );

    Equivalent to ``emplace(std::forward<P>(value))``.

    This overload only participates in overload resolution if
    ``std::is_constructible<value_type, P&&>::value`` is ``true``.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        template <typename P>
        iterator insert( const_iterator hint, P&& value );

    Equivalent to ``emplace_hint(hint, std::forward<P>(value))``.

    This overload only participates in overload resolution if
    ``std::is_constructible<value_type, P&&>::value`` is ``true``.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        std::pair<iterator, bool> insert( value_type&& value );

    Attempts to insert ``value`` into the container using move semantics.

    ``value`` is left in a valid, but unspecified state.

    **Returns**: ``std::pair<iterator, bool>``, where ``iterator`` points to the inserted
    element or to an existing element with equal key. Boolean value is ``true``
    if insertion took place; ``false``, otherwise.

    **Requirements**: the type ``value_type`` must meet the ``MoveInsertable`` requirements from
    the [container.requirements] ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        iterator insert( const_iterator hint, value_type&& other );

    Attempts to insert ``value`` into the container using move semantics.

    Optionally uses the parameter ``hint`` as a suggestion to where the element should be placed.

    ``value`` is left in a valid, but unspecified state.

    **Returns**: an ``iterator`` to the inserted element or to an existing element with equal key.

    **Requirements**: the type ``value_type`` must meet the ``MoveInsertable`` requirements from
    the [container.requirements] ISO C++ Standard section.

Inserting sequences of elements
-------------------------------

    .. code:: cpp

        template <typename InputIterator>
        void insert( InputIterator first, InputIterator last );

    Attempts to insert all items from the half-open interval ``[first, last)``
    into the container.

    If the interval ``[first, last)`` contains multiple elements with equal keys,
    it is unspecified which element should be inserted.

    **Requirements**: the type ``InputIterator`` must meet the requirements of `InputIterator`
    from the ``[input.iterators]`` ISO C++ Standard section.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        void insert( std::initializer_list<value_type> init );

    Equivalent to ``insert(init.begin(), init.end())``.

Inserting nodes
---------------

    .. code:: cpp

        std::pair<iterator, bool> insert( node_type&& nh );

    If the node handle ``nh`` is empty, does nothing.

    Otherwise, attempts to insert the node owned by ``nh`` into the container.

    If the insertion fails, node handle ``nh`` keeps ownership of the node.

    Otherwise, ``nh`` is left in an empty state.

    No copy or move constructors of ``value_type`` are performed.

    The behavior is undefined if ``nh`` is not empty and ``get_allocator() != nh.get_allocator()``.

    **Returns**: ``std::pair<iterator, bool>``, where ``iterator`` points to the
    inserted element or to an existing element with key equal to
    ``nh.key()``. Boolean value is ``true`` if insertion took place; ``false``, otherwise.

---------------------------------------------------------------------------------------------

    .. code:: cpp

        iterator insert( const_iterator hint, node_type&& nh );

    If the node handle ``nh`` is empty, does nothing.

    Otherwise, attempts to insert the node owned by ``nh`` into the container.

    Optionally uses the parameter ``hint`` as a suggestion to where the node should be placed.

    If the insertion fails, node handle ``nh`` keeps ownership of the node.

    Otherwise, ``nh`` is left in an empty state.

    No copy or move constructors of ``value_type`` are performed.

    The behavior is undefined if ``nh`` is not empty and ``get_allocator() != nh.get_allocator()``.

    **Returns**: an iterator pointing to the inserted element or to an existing element
    with key equal to ``nh.key()``.

**Merging containers**

    .. code:: cpp

        template <typename SrcHash, typename SrcKeyEqual>
        void merge( concurrent_unordered_map<Key, T, SrcHash, SrcKeyEqual, Allocator>& source );

        template <typename SrcHash, typename SrcKeyEqual>
        void merge( concurrent_unordered_map<Key, T, SrcHash, SrcKeyEqual, Allocator>&& source );

        template <typename SrcHash, typename SrcKeyEqual>
        void merge( concurrent_unordered_multimap<Key, T, SrcHash, SrcKeyEqual, Allocator>& source );

        template <typename SrcHash, typename SrcKeyEqual>
        void merge( concurrent_unordered_multimap<Key, T, SrcHash, SrcKeyEqual, Allocator>&& source );

    Transfers those elements from ``source`` which keys do not exist in the container.

    In case of merging with the container with multiple elements with equal keys,
    it is unspecified which element would be transferred.

    No copy or move constructors of ``value_type`` are performed.

    The behavior is undefined if ``get_allocator() != source.get_allocator()``.
