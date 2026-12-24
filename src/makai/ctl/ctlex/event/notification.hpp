#ifndef CTL_EX_EVENT_NOTIFICATION_H
#define CTL_EX_EVENT_NOTIFICATION_H

#include "../../ctl/exnamespace.hpp"
#include "../../ctl/container/functor.hpp"
#include "../../ctl/container/pointer/reference.hpp"
#include "../../ctl/container/strings/string.hpp"
#include "../../ctl/container/map/map.hpp"
#include "../../ctl/container/dictionary.hpp"

#include "../data/value.hpp"

CTL_EX_NAMESPACE_BEGIN

/// @brief Notifiable object abstract class.
/// @tparam I Server ID.
template<usize I = 0>
class ANotifiable {
public:
	/// @brief Notification message interface.
	struct IMessage {
		virtual ~IMessage() {}
	};

	template <class... TArgs>
	struct SimpleMessage: IMessage, Tuple<TArgs...> {
		SimpleMessage() {}

		SimpleMessage(TArgs... args): Tuple<TArgs...>(args...) {}

		virtual ~SimpleMessage() {}

		Tuple<TArgs...>& tuple() 				{return *this;}
		Tuple<TArgs...> const& tuple() const	{return *this;}
	};

	struct ValueMessage: IMessage {
		ValueMessage() {}

		ValueMessage(Data::Value const& value): value(value) {}

		virtual ~ValueMessage() {}

		Data::Value value;
	};

	/// @brief Server ID.
	constexpr static usize ID = I;

	/// @brief Message handle type.
	typedef Reference<IMessage const>	MessageHandleType;
	/// @brief Signal list type.
	typedef ref<ANotifiable>			ReceiverType;
	/// @brief Signal list type.
	typedef List<ReceiverType>			ReceiverList;
	/// @brief Signal database type.
	typedef Dictionary<ReceiverList>	SignalDatabase;

	/// @brief Default constructor.
	ANotifiable() {}

	/// @brief Subscribes the object to a signal.
	/// @param signal Signal name.
	ANotifiable(String const& signal)		{subscribeTo(signal);	}
	/// @brief Subscribes the object to a series of signals.
	/// @param signals Signals to attach to.
	ANotifiable(StringList const& signals)	{subscribeTo(signals);	}

	/// @brief Destructor.
	virtual ~ANotifiable() {unsubscribeFromAll();}

	/// @brief Gets alled when this object receives a message. MUST be implemented.
	/// @param event Signal that fired the message.
	/// @param message Message associated with the signal.
	virtual void onMessage(String const& signal, MessageHandleType const& message) = 0;

	/// @brief Receives a message from a signal.
	/// @param event Signal that fired the message.
	/// @param message Message associated with the signal.
	void receive(String const& signal, MessageHandleType const& message) {
		onMessage(signal, message);
	}

	/// @brief Subscribes this object to a signal.
	/// @param signal Signal name.
	/// @return Reference to self.
	ANotifiable& subscribeTo(String const& signal) {
		if (!db.contains(signal))
			db[signal] = ReceiverList::from(this);
		else db[signal].pushBack(this);
		added[signal] = true;
		return *this;
	}

	/// @brief Subscribes this object to a series of signals.
	/// @tparam ...Args Argument types.
	/// @param ...signals Signals to subscribe to.
	/// @return Reference to self.
	template <typename... Args>
	ANotifiable& subscribeTo(Args const&... signals)
	requires (... && Type::CanBecome<Args, String>) {
		(..., subscribeTo(signals));
		return *this;
	}

	/// @brief Unsubscribes this object from a signal.
	/// @param signal Signal to unsubscribe.
	/// @return Reference to self.
	ANotifiable& unsubscribeFrom(String const& signal) {
		if (db.contains(signal) && added.contains(signal))
			db[signal].eraseLike(this);
		added.erase(signal);
		return *this;
	}

	/// @brief Unsubscribes this object from a series of signals.
	/// @tparam ...Args Argument types.
	/// @param ...signals Signals to unsubscribe.
	/// @return Reference to self.
	template <typename... Args>
	ANotifiable& unsubscribeFrom(Args const&... signals)
	requires (... && Type::CanBecome<Args, String>) {
		(..., unsubscribeFrom(signals));
		return *this;
	}

	/// @brief Unsubscribes from all signals this object registere to.
	/// @return Reference to self.
	ANotifiable& unsubscribeFromAll() {
		for (auto [name, isAdded]: added.items())
			if (isAdded) unsubscribeFrom(name);
		added.clear();
		return *this;
	}

	/// @brief Broadcasts a message to a signal.
	/// @param signals Signal to broadcast.
	/// @param msg Message to pass.
	static void broadcast(String const& signal, MessageHandleType const& msg = nullptr) {
		if (db.contains(signal))
			for (ReceiverType s: db[signal])
				s->receive(signal, msg);
	}

	/// @brief Broadcasts a message to a series of signals.
	/// @param signals Signals to broadcast.
	/// @param msg Message to pass.
	static void broadcast(StringList const& signals, MessageHandleType const& msg = nullptr) {
		for (String const& s: signals)
			broadcast(s, msg);
	}

	/// @brief Broadcasts a series of notifications.
	/// @param notifs Pairs of notifications and their messages.
	static void broadcast(List<KeyValuePair<String, MessageHandleType>> const& notifs) {
		for (auto const& [sig, msg]: notifs)
			broadcast(sig, msg);
	}

private:
	/// @brief Signals this object is registered to.
	Map<String, bool> added;

	/// @brief All registered notifications.
	inline static SignalDatabase db;
};

/// @brief Specialized notification handler.
/// @tparam ...Args Message argument types.
/// @note Only allows one action to be registered per signal. If you need multiple actions, use `NotificationServer`.
template<typename... Args>
struct Notification {
	typedef Signal<Args...>	SignalType;

	using Wrapper = Instance<SignalType, SignalType>;

	/// @brief Default constructor.
	Notification() {}

	/// @brief Registers which signal this notification should fire.
	/// @param name Signal name.
	Notification(String const& name): id(name)											{}
	/// @brief Subscribes an action to a signal.
	/// @param name Signal name.
	/// @param action Action to perform for the signal.
	Notification(String const& name, SignalType const& action): Notification(name)		{db[id] = (func = Wrapper::create(action));}
	/// @brief Copy constructor.
	/// @param other `Notification` to get the name from.
	/// @return Reference to self.
	Notification(Notification const& other): Notification(other.id)						{}
	/// @brief Move constructor.
	/// @param other `Notification` to move.
	/// @return Reference to self.
	Notification(Notification&& other): Notification(other.id, other.func)				{}

	/// @brief Registers which signal this notification should fire.
	/// @param name Signal name.
	/// @return Reference to self.
	Notification& operator=(String const& name)			{id = name; return *this;								}
	/// @brief Copy assignment operator.
	/// @param other `Notification` to get the name from.
	/// @return Reference to self.
	Notification& operator=(Notification const& other)	{id = other.id; return *this;							}
	/// @brief Move assignment operator.
	/// @param other `Notification` to move.
	/// @return Reference to self.
	Notification& operator=(Notification&& other)		{id = other.id; moveFunction(other.func); return *this;	}

	/// @brief Destructor.
	~Notification() {clear();}

	/// @brief Emits a signal.
	/// @param ...args Values to pass for the signal.
	/// @return Reference to self.
	Notification const& emit(Args... args) const {
		if (db.contains(id))
			db[id]->invoke(args...);
		return *this;
	}
	/// @brief Emits a signal.
	/// @param ...args Values to pass for the signal.
	/// @return Reference to self.
	Notification& emit(Args... args) {
		if (db.contains(id))
			db[id]->invoke(args...);
		return *this;
	}
	/// @brief Emits a signal.
	/// @param ...args Values to pass for the signal.
	/// @return Reference to self.
	Notification const& operator()(Args... args) const	{return emit(args...);	}
	/// @brief Emits a signal.
	/// @param ...args Values to pass for the signal.
	/// @return Reference to self.
	Notification& operator()(Args... args)				{return emit(args...);	}

private:
	void clear() {
		if (db[id] == func) db[id] = null;
	}

	void moveFunction(Wrapper& f) {
		if (f) {
			db[id] = (func = f);
			f = null;
		}
	}

	Notification(String const& name, Wrapper& action): Notification(name) {moveFunction(action);}

	/// @brief Registered signal, if owner.
	Wrapper	func;
	/// @brief Signal name.
	String	id;

	/// @brief All registered signals.
	inline static Dictionary<Wrapper> db;
};

CTL_EX_NAMESPACE_END

#endif // CTL_EX_EVENT_NOTIFICATION_H
