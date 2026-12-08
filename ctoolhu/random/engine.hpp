//----------------------------------------------------------------------------
// Author:		Martin Klemsa
//----------------------------------------------------------------------------
#ifndef _ctoolhu_random_engine_included_
#define _ctoolhu_random_engine_included_

#include "../singleton/holder.hpp"
#include <cassert>
#include <mutex>
#include <random>

namespace Ctoolhu::Random::Private {

	//Random generator engine shared by all the generators.
	//The generators can be used from multiple threads (e.g. jobs in a thread pool),
	//so access to the underlying engine is serialised.
	template <class Engine>
	class LockedEngine {

	  public:

		using result_type = typename Engine::result_type;

		static constexpr result_type min() { return Engine::min(); }
		static constexpr result_type max() { return Engine::max(); }

		result_type operator()()
		{
			if (_threadEngine)
				return (*_threadEngine)();

			std::lock_guard lock{_mutex};
			return _engine();
		}

		//Gives the current thread an engine of its own for the lifetime of the object.
		//Generators used on the thread then neither wait for the shared engine nor depend on what the other threads draw from it.
		class ThreadScope {

		  public:

			explicit ThreadScope(result_type seed)
			:
				_engine{seed}
			{
				assert(!_threadEngine && "The thread already has its own random engine");
				_threadEngine = &_engine;
			}

			~ThreadScope()
			{
				_threadEngine = nullptr;
			}

			ThreadScope(const ThreadScope &) = delete;
			ThreadScope &operator=(const ThreadScope &) = delete;

		  private:

			Engine _engine;
		};

		void seed(result_type value = Engine::default_seed)
		{
			std::lock_guard lock{_mutex};
			_engine.seed(value);
		}

	  private:

		Engine _engine;
		std::mutex _mutex;
		static inline thread_local Engine *_threadEngine{nullptr}; //used instead of the shared engine if set
	};

	using RandomEngine = LockedEngine<std::mt19937>; //random generator engine
	using SingleRandomEngine = Singleton::Holder<RandomEngine>;

}

namespace Ctoolhu::Random {

	using ThreadEngine = Private::RandomEngine::ThreadScope;

}

#endif //file guard
