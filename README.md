# Ctoolhu

A header-only C++ library of general-purpose tools and lightweight implementations of common design patterns.

- Modern C++ (C++20 or later), built on [Boost](https://www.boost.org) and the [Loki](http://loki-lib.sourceforge.net/) singleton
- Platform-independent
- Works with [Emscripten](https://github.com/emscripten-core/emscripten) for WebAssembly builds. Several components exist mainly to make WebAssembly builds work reliably.

## Contents

| Module | Header(s) | What it gives you |
|---|---|---|
| [event](#event) | `event/firer.hpp`, `event/subscriber.hpp`, `event/free_subscriber.hpp` | Event aggregator: decoupled publish/subscribe with automatic subscription |
| [filesystem](#filesystem) | `filesystem/directory_creator.hpp` | Create a directory (and its parents) when it's needed |
| [maths](#maths) | `maths/comparer.hpp` | Floating-point comparison with an epsilon |
| [memory](#memory) | `memory/object_pool.hpp` | Constant-time object pool that hands out `std::unique_ptr` |
| [property_tree](#property_tree) | `property_tree/ptree_ext.hpp` | Build JSON arrays with `boost::property_tree` |
| [random](#random) | `random/generator.hpp`, `random/selector.hpp` | Thread-safe random number generators and random element selection |
| [singleton](#singleton) | `singleton/holder.hpp` | Singleton holder with a lifetime that suits Emscripten |
| [std_ext](#std_ext) | `std_ext.hpp` | Container-level shortcuts for standard algorithms, plus combinations |
| [thread](#thread) | `thread/async.hpp`, `thread/pool.hpp`, `thread/proxy.hpp`, `thread/lockable.hpp` | Thread pool, `std::async` replacement, object-level locking |
| [time](#time) | `time/timer.hpp` | Stopwatch |
| [typesafe](#typesafe) | `typesafe/id.hpp` | Strongly typed ids that can't be mixed up |
| [visitor](#visitor) | `visitor/visitor.hpp`, `visitor/visitable.hpp` | Boilerplate for the visitor pattern |

## Getting started

Ctoolhu is header-only, so there is nothing to build or link.

1. Put the repository root on your include path.
2. Make Boost available on your include path. Only header-only Boost libraries are used: Signals2, Pool, Random and PropertyTree.
3. Compile as C++20 or later.
4. Include what you need:

```cpp
#include <ctoolhu/thread/async.hpp>
```

The Loki singleton comes bundled in `ctoolhu/singleton/loki`, so you don't need to install it.

All code lives in the `Ctoolhu` namespace, except `std_ext`, which is meant to read like the standard library. Anything in a `Private` namespace is an implementation detail.

## Usage

### event

The aggregator lets publishers and subscribers communicate without knowing about each other. An event is any plain type, and there is one aggregator per event type.

```cpp
#include <ctoolhu/event/firer.hpp>
#include <ctoolhu/event/subscriber.hpp>
#include <ctoolhu/event/free_subscriber.hpp>

using namespace Ctoolhu::Event;

struct Saved {};                     // an event without data
struct Progress { int percent; };    // an event with data

// Inheriting from Subscriber subscribes on(Event *) handlers when the object is constructed
// and unsubscribes them when it is destroyed. A missing handler is a compile error.
class StatusBar : Subscriber<Saved, Progress> {
	void on(Saved *) override { /* ... */ }
	void on(Progress *p) override { /* p->percent */ }
};

// FreeSubscriber attaches handlers without inheritance. They are disconnected when it is destroyed.
FreeSubscriber subs;
subs.Subscribe<Progress>([](Progress *p) { /* ... */ });
subs.Subscribe<Saved>(&logger, &Logger::onSaved);   // member function, with or without the event argument

Fire<Saved>();             // an event without data, fired by type only
Fire(Progress{50});        // a temporary
Progress p{0};
Fire(p);                   // by reference, so handlers can write data back into it
```

An event type that has never had a subscriber costs almost nothing to fire. `ctoolhu/event/events.h` defines a general-purpose `Message` event.

### filesystem

```cpp
#include <ctoolhu/filesystem/directory_creator.hpp>

class Cache {
	// creates the directory if needed and returns the path, so that it can initialise a member
	std::filesystem::path _dir{Ctoolhu::FileSystem::EnsureDirectoryExists(root / "cache")};
};
```

It throws `std::filesystem::filesystem_error` if the directory can't be created.

### maths

```cpp
#include <ctoolhu/maths/comparer.hpp>

using C = Ctoolhu::Maths::Comparer<>;              // float, 5 decimal places
C::equal(1.0f, 1.000001f);                         // true
C::lessOrEqual(x, 2);

using D = Ctoolhu::Maths::Comparer<double, 12>;    // double, 12 decimal places
```

### memory

`ObjectPool` works like `boost::object_pool`, but allocation and deallocation take constant time, and objects are handed out as `std::unique_ptr`, which returns them to the pool automatically.

```cpp
#include <ctoolhu/memory/object_pool.hpp>

using namespace Ctoolhu::Memory;

ObjectPool<Node> pool;                                     // returns an empty pointer when memory runs out
ObjectPool<Node, PoolThrowOnMallocErrorsPolicy> strict;    // throws std::bad_alloc instead

auto node = pool.make_unique(args...);                     // ObjectPool<Node>::unique_ptr_t
```

Destroy every pointer before you destroy the pool, and never call `release()` on one.

### property_tree

```cpp
#include <ctoolhu/property_tree/ptree_ext.hpp>

using boost::property_tree::ptree;

ptree root;
root.add_child("users", Ctoolhu::PropertyTree::create_array(users, [](const User &u, ptree &pt) {
	pt.put("name", u.name);
}));
```

Elements that end up empty are left out of the array.

### random

All generators share one `std::mt19937` engine, and access to it is locked, so they are safe to use from several threads.

```cpp
#include <ctoolhu/random/generator.hpp>
#include <ctoolhu/random/selector.hpp>

using namespace Ctoolhu::Random;

IntGenerator dice(1, 6);           // also SmallIntGenerator, FloatGenerator
int roll = dice();

BoolGenerator coin;
StaticGenerator<0, 99> percent;    // bounds fixed at compile time

auto const &pick = Select(items);  // a random element of a non-empty container
```

To get reproducible sequences, seed the shared engine with `Private::SingleRandomEngine::Instance().seed(n)`. If you define `_DEBUG_RAND`, every generated number is also fired as an `Event::Message`.

### singleton

```cpp
#include <ctoolhu/singleton/holder.hpp>

using SingleConfig = Ctoolhu::Singleton::Holder<Config>;
SingleConfig::Instance().load();
```

This is `Loki::SingletonHolder`. For Emscripten builds it uses the `NoDestroy` lifetime policy, because `atexit` handlers never run under the default `NO_EXIT_RUNTIME`.

### std_ext

These are container-level shortcuts for standard algorithms. Debug builds assert the preconditions, such as the input being sorted.

```cpp
#include <ctoolhu/std_ext.hpp>

std_ext::contains(v, 42);
std_ext::contains_any(v, other);
std_ext::accumulate(v, 0);
std_ext::binary_search(sorted, 42);
std_ext::binary_find(sorted, 42);          // an iterator, or end
std_ext::count_sorted(sorted, 42);
std_ext::insert_sorted(sorted, 42);
std_ext::erase(v, 42);                     // the first occurrence
std_ext::erase_if(boostVector, pred);
std_ext::erase_duplicates(sorted);
std_ext::concat(dest, src);                // src may be dest itself
std_ext::concat_move(dest, src);

// iterate over all k-combinations, starting from a sorted container
std::vector<int> c{1, 2, 3, 4, 5};
do {
	// the first 3 elements of c are the current combination
} while (std_ext::next_combination(c, 3));
```

`next_k_permutation` does the same for k-permutations.

### thread

```cpp
#include <ctoolhu/thread/async.hpp>
#include <ctoolhu/thread/lockable.hpp>
#include <ctoolhu/thread/proxy.hpp>

using namespace Ctoolhu::Thread;

// Runs on the shared thread pool (SinglePool). Arguments are copied, as with std::async;
// use std::ref to pass a reference. Move-only arguments are supported.
auto result = Async([](int a, int b) { return a + b; }, 1, 2);
int sum = result.get();

// a pool of your own; the destructor runs every job already queued, then joins the threads
Pool pool{4};
auto f = pool.submit(job);

// object-level locking
struct Account : Lockable<std::mutex> { int balance = 0; };

Account acc;
LockingProxy<Account>{&acc}->balance += 10;   // locked for the duration of the expression
std::lock_guard lock{acc};                    // Lockable also works with the standard lock types
```

`Async` is intended to replace `std::async` in Emscripten builds. There, `std::async` creates a new thread for every call, and threads that live only briefly can be left dangling. `Future<T>` wraps a `std::future` and waits for the job to finish when it is destroyed, as a future from `std::async` does.

### time

```cpp
#include <ctoolhu/time/timer.hpp>

Ctoolhu::Time::Timer<std::chrono::milliseconds> timer;
work();
auto elapsed = timer.ElapsedTime();   // std::chrono::milliseconds
timer.StartClock();                   // restart
```

### typesafe

`Id` gives each kind of object its own id type, so ids of different objects can't be mixed up.

```cpp
#include <ctoolhu/typesafe/id.hpp>

using namespace Ctoolhu::TypeSafe;

using LessonId  = Id<class Lesson>;                         // int, explicit conversion only
using TeacherId = Id<class Teacher, long, ImplicitConversion>;

LessonId a{5};
a.value();                     // 5
// a == TeacherId{5};          // doesn't compile
std::unordered_set<LessonId> ids;
```

An `Id` is the same size as the underlying type and is trivially copyable. It can be compared, hashed, printed and used in constant expressions.

### visitor

```cpp
#include <ctoolhu/visitor/visitor.hpp>
#include <ctoolhu/visitor/visitable.hpp>

using namespace Ctoolhu::Visitor;

struct Circle;
struct Square;
using ShapeVisitor = ConstVisitor<double, Circle, Square>;   // or Visitor<> for non-const visits

struct Shape  : VisitableRoot<ShapeVisitor> {};
struct Circle : Visitable<Circle, Shape, ShapeVisitor> { double r; };
struct Square : Visitable<Square, Shape, ShapeVisitor> { double a; };

struct Area : ShapeVisitor {
	double visit(const Circle &c) override { return 3.14159 * c.r * c.r; }
	double visit(const Square &s) override { return s.a * s.a; }
};

Area area;
double total = shape->accept(area);
```

## Building the tests

The tests use [GoogleTest](https://github.com/google/googletest) and are in `test/`.

1. Open `Ctoolhu.slnx` in Visual Studio. The `Ctoolhu.Test` project compiles as C++23.
2. vcpkg (manifest mode, `vcpkg.json`) installs GoogleTest.
3. The project expects Boost at `..\boost\boost_1_87_0`, relative to the repository. Change *Additional Include Directories* if your copy is somewhere else.
4. Build and run `Ctoolhu.Test`.

The `Ctoolhu` project exists only so the headers can be browsed in the IDE, and it is excluded from the build. `Ctoolhu.natvis` makes the Visual Studio debugger show a `TypeSafe::Id` as its plain value.

## Used by

- [Skolaris](https://skolaris.net): online school timetable software

## License

MIT. See [LICENSE](LICENSE).

`thread/pool.hpp`, `thread/queue.hpp` and `thread/future.hpp` are based on [a thread pool by Will Pearce](http://roar11.com/2016/01/a-platform-independent-thread-pool-using-c14/) and keep its BSD 2-clause license notice. The bundled Loki singleton (© Andrei Alexandrescu, from *Modern C++ Design*) keeps its original permissive notice.
