package org.ckarta.servlet;

import java.util.Objects;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.Executor;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;
import java.util.logging.Level;
import java.util.logging.Logger;

/**
 * Internal Servlet async lifecycle core.
 *
 * <p>This class deliberately does not implement jakarta.servlet.AsyncContext yet.
 * It contains only container-side lifecycle semantics that do not require the
 * Jakarta Servlet API artifact. A Jakarta-facing adapter maps the official API
 * to this core without exposing native connection state.</p>
 */
public final class CkartaAsyncContext
{
	private static final Logger LOGGER =
			Logger.getLogger(CkartaAsyncContext.class.getName());

	public enum TerminalEvent
	{
		COMPLETE,
		TIMEOUT,
		ERROR,
		CLIENT_DISCONNECT,
		SHUTDOWN
	}

	public enum State
	{
		ACTIVE,
		COMPLETING,
		COMPLETED,
		/* Native has a winner; Java awaits an explicit correlated outcome. */
		TERMINAL_PENDING,
		TIMING_OUT,
		ERRORED,
		RECYCLED
	}

	public enum TerminalDecision
	{
		CLAIMED,
		/* Another caller already owns the same native terminal event. */
		ALREADY_SAME,
		/* A different native terminal event owns the request. */
		LOST,
		ERROR
	}

	@FunctionalInterface
	public interface TerminalGate
	{
		TerminalDecision tryTerminal(TerminalEvent event);
	}

	@FunctionalInterface
	public interface TerminalSink
	{
		void onTerminal(TerminalEvent event, Throwable error);
	}

	@FunctionalInterface
	public interface Listener
	{
		void onEvent(TerminalEvent event, Throwable error);
	}

	private final Executor executor;
	private final TerminalSink terminalSink;
	private final CkartaAsyncCycleBinding cycleBinding;
	private final TerminalGate terminalGate;
	private final AtomicReference<State> state =
			new AtomicReference<>(State.ACTIVE);
	private final Object lifecycleLock = new Object();
	private int inFlightTasks;
	/* Protected by lifecycleLock; reserves terminal publication across native arbitration. */
	private boolean terminalAttemptInProgress;
	private final AtomicBoolean listenerFired = new AtomicBoolean(false);
	private final CopyOnWriteArrayList<Listener> listeners =
			new CopyOnWriteArrayList<>();

	public CkartaAsyncContext(Executor executor, TerminalSink terminalSink)
	{
		this(executor, terminalSink, null);
	}

	public CkartaAsyncContext(
			Executor executor,
			TerminalSink terminalSink,
			CkartaAsyncCycleBinding cycleBinding)
	{
		this.executor = Objects.requireNonNull(executor, "executor");
		this.terminalSink = Objects.requireNonNull(terminalSink, "terminalSink");
		this.cycleBinding = cycleBinding;
		this.terminalGate = cycleBinding == null
				? null : cycleBinding.terminalGate();
	}

	CkartaAsyncCycleBinding cycleBinding()
	{
		return cycleBinding;
	}

	public State state()
	{
		return state.get();
	}

	public void addListener(Listener listener)
	{
		Objects.requireNonNull(listener, "listener");
		synchronized (lifecycleLock)
		{
			checkActive();
			listeners.add(listener);
		}
	}

	public void start(Runnable runnable)
	{
		Objects.requireNonNull(runnable, "runnable");
		synchronized (lifecycleLock)
		{
			checkActive();
			++inFlightTasks;
		}

		AtomicBoolean taskRetired = new AtomicBoolean(false);
		try
		{
			executor.execute(() ->
			{
				try
				{
					runnable.run();
				}
				catch (Throwable error)
				{
					reportFailure("async-start-task", TerminalEvent.ERROR,
							runnable.getClass().getName(), error);
					tryTerminate(TerminalEvent.ERROR, error, false);
				}
				finally
				{
					if (taskRetired.compareAndSet(false, true))
					{
						finishTask();
					}
				}
			});
		}
		catch (RuntimeException error)
		{
			if (taskRetired.compareAndSet(false, true))
			{
				finishTask();
			}
			if (tryTerminate(TerminalEvent.ERROR, error, true))
			{
				throw error;
			}
			throw new IllegalStateException(
					"async operation is no longer active", error);
		}
	}

	private void finishTask()
	{
		synchronized (lifecycleLock)
		{
			--inFlightTasks;
			lifecycleLock.notifyAll();
		}
	}

	public void complete()
	{
		if (!tryTerminate(TerminalEvent.COMPLETE, null, true))
		{
			throw new IllegalStateException("async operation is no longer active");
		}
	}

	public void timeout()
	{
		tryTerminate(TerminalEvent.TIMEOUT, null, false);
	}

	public void error(Throwable error)
	{
		Objects.requireNonNull(error, "error");
		tryTerminate(TerminalEvent.ERROR, error, false);
	}

	public void clientDisconnect()
	{
		tryTerminate(TerminalEvent.CLIENT_DISCONNECT, null, false);
	}

	public void shutdown()
	{
		tryTerminate(TerminalEvent.SHUTDOWN, null, false);
	}

	public void recycle()
	{
		synchronized (lifecycleLock)
		{
			if (state.get() != State.COMPLETED || inFlightTasks != 0)
			{
				throw new IllegalStateException(
						"async context can only be recycled after completion and task retirement");
			}
			state.set(State.RECYCLED);
		}
	}

	private boolean tryTerminate(
			TerminalEvent event, Throwable error, boolean failOnRace)
	{
		/*
		 * Reserve the lifecycle before calling the native bridge. The bridge
		 * is deliberately outside lifecycleLock, but no new task/listener or
		 * second terminal attempt may enter during this gap.
		 */
		synchronized (lifecycleLock)
		{
			if (state.get() != State.ACTIVE || terminalAttemptInProgress)
			{
				if (failOnRace)
				{
					throw new IllegalStateException(
							"async operation is no longer active");
				}
				return false;
			}
			terminalAttemptInProgress = true;
		}

		TerminalDecision decision = TerminalDecision.CLAIMED;
		try
		{
			if (terminalGate != null)
			{
				decision = terminalGate.tryTerminal(event);
				if (decision == null)
				{
					decision = TerminalDecision.ERROR;
				}
			}
		}
		catch (RuntimeException | Error failure)
		{
			synchronized (lifecycleLock)
			{
				terminalAttemptInProgress = false;
				lifecycleLock.notifyAll();
			}
			throw failure;
		}

		if (decision == TerminalDecision.ERROR)
		{
			synchronized (lifecycleLock)
			{
				terminalAttemptInProgress = false;
				lifecycleLock.notifyAll();
			}
			if (failOnRace)
			{
				throw new IllegalStateException(
						"native async terminal arbitration failed");
			}
			return false;
		}
		if (decision == TerminalDecision.LOST
				|| decision == TerminalDecision.ALREADY_SAME)
		{
			synchronized (lifecycleLock)
			{
				/*
				 * Native ownership already exists, but this call does not
				 * possess the winning event/result needed to publish Java
				 * listeners or response state. Block further admissions
				 * until an explicit winner-notification path is integrated.
				 */
				state.set(State.TERMINAL_PENDING);
				terminalAttemptInProgress = false;
				lifecycleLock.notifyAll();
			}
			return false;
		}

		State terminalState = switch (event)
		{
			case COMPLETE -> State.COMPLETING;
			case TIMEOUT -> State.TIMING_OUT;
			default -> State.ERRORED;
		};

		synchronized (lifecycleLock)
		{
			if (!state.compareAndSet(State.ACTIVE, terminalState))
			{
				terminalAttemptInProgress = false;
				lifecycleLock.notifyAll();
				return false;
			}
			terminalAttemptInProgress = false;
			lifecycleLock.notifyAll();
		}

		RuntimeException sinkFailure = null;
		try
		{
			terminalSink.onTerminal(event, error);
		}
		catch (RuntimeException failure)
		{
			sinkFailure = failure;
			reportFailure("terminal-sink", event, "TerminalSink", failure);
		}
		finally
		{
			try
			{
				fireListenerOnce(event, error);
			}
			finally
			{
				/*
				 * Invalidate the native cycle before publishing COMPLETED.
				 * recycle() uses the same lock and cannot overtake this edge.
				 */
				if (cycleBinding != null)
				{
					cycleBinding.invalidate();
				}
				synchronized (lifecycleLock)
				{
					state.set(State.COMPLETED);
					lifecycleLock.notifyAll();
				}
			}
		}

		if (sinkFailure != null && failOnRace)
		{
			throw sinkFailure;
		}

		return true;
	}

	private void fireListenerOnce(TerminalEvent event, Throwable error)
	{
		if (!listenerFired.compareAndSet(false, true))
		{
			return;
		}

		for (Listener listener : listeners)
		{
			try
			{
				listener.onEvent(event, error);
			}
			catch (Throwable failure)
			{
				/*
				 * Listener failure must not alter the already-linearized
				 * terminal outcome, but must remain visible to operators.
				 */
				reportFailure("terminal-listener", event,
						listener.getClass().getName(), failure);
			}
		}
	}

	private void reportFailure(String phase, TerminalEvent event,
			String subject, Throwable failure)
	{
		String identity = cycleBinding == null
				? "request_id=unbound owner_token=unbound lifetime_token=unbound cycle_id=unbound"
				: "request_id=" + cycleBinding.requestId()
						+ " owner_token=" + cycleBinding.ownerToken()
						+ " lifetime_token=" + cycleBinding.lifetimeToken()
						+ " cycle_id=" + cycleBinding.cycleId();
		LOGGER.log(Level.SEVERE, "phase=" + phase + " event=" + event
				+ " subject=" + subject + " " + identity, failure);
	}

	private void checkActive()
	{
		if (state.get() != State.ACTIVE || terminalAttemptInProgress)
		{
			throw new IllegalStateException(
					"async context is no longer active");
		}
	}
}
