//----------------------------------------------------------------------------
// Author:		Martin Klemsa
//----------------------------------------------------------------------------
#ifndef _ctoolhu_event_aggregator_included_
#define _ctoolhu_event_aggregator_included_

#include "../singleton/holder.hpp"
#include <boost/signals2.hpp>
#include <atomic>
#include <type_traits>

namespace Ctoolhu::Event {

	using connection_t = boost::signals2::connection;

	namespace Private {

		//facilitates event handling between unrelated publishers and subscribers
		template <class Event>
		class Aggregator {

			static_assert(!std::is_const_v<Event> && !std::is_reference_v<Event>, "Events are fired and subscribed to by their plain type");

		  public:

			Aggregator(const Aggregator &) = delete;
			Aggregator &operator=(const Aggregator &) = delete;
			Aggregator(Aggregator &&) = delete;
			Aggregator &operator=(Aggregator &&) = delete;

			using signal_t = boost::signals2::signal<void (Event *)>;
			using slot_t = typename signal_t::slot_type;
			  
			connection_t Subscribe(const slot_t &handler)
			{
				_subscribed.store(true);
				return _signal.connect(handler);
			}

			void Fire(Event &e) const
			{
				if (_hasSubscribed())
					_signal(&e);
			}

			//overload for temporaries
			void Fire(Event &&e) const
			{
				if (_hasSubscribed())
					_signal(&e);
			}

			void Fire(const Event &e) const = delete;

		  private:

			friend struct Loki::CreateUsingNew<Aggregator>;
			Aggregator() noexcept = default;

			//Firing goes through a lock in the signal even when it has no slots, which is wasteful for frequently fired events nobody listens to.
			//The signal is thus left alone until the first subscription.
			[[nodiscard]] bool _hasSubscribed() const noexcept
			{
				return _subscribed.load();
			}

			signal_t _signal;
			std::atomic<bool> _subscribed{false}; //set by the first subscription, never cleared
		};

		template <class Event>
		using SingleAggregator = Singleton::Holder<Private::Aggregator<Event>>;

	} //ns Private

} //ns Ctoolhu::Event

#endif
