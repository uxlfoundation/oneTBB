=================
TaskGroupTaskBody
=================
**[req.task_group_task_body]**

A type `Body` satisfies `TaskGroupTaskBody` if it meets the ``CopyConstructible`` requirements
from the [copyconstructible] section of the ISO C++ Standard, as well as one of the following two
alternative requirements for ``operator()``:

**TaskGroupTaskBody Requirements: Pseudo-Signature, Semantics**

.. cpp:function:: Body::Body(const Body&)

    Copy constructor.

.. cpp:function:: void operator()() const

    Executes the task body.

----------------------------------------------------------------

Alternative 2:

.. cpp:function:: task_handle operator()() const

    Executes the task body. If the returned ``task_handle`` is non-empty, it serves as an optimization hint
    for the task that could be executed next. Either way, the task is submitted for execution implicitly.

    If the returned ``task_handle`` owns a task that belongs to a different ``task_group``, the behavior is undefined.

.. note::

    Execution of the task owned by the returned ``task_handle`` is not guaranteed to occur immediately, nor to be performed
    by the same thread.

See also:

* :doc:`task_group Class <../../task_scheduler/task_group/task_group_cls.rst>`
* :doc:`Task Scheduler Bypass </main/tbb_userguide/Task_Scheduler_Bypass>`
