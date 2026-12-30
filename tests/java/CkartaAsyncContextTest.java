package org.ckarta.servlet;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import java.util.logging.Handler;
import java.util.logging.LogRecord;
import java.util.logging.Logger;

public final class CkartaAsyncContextTest
{
	private CkartaAsyncContextTest()
	{
	}

	public static void main(String[] args) throws Exception
	{

		Logger coreLogger = Logger.getLogger(CkartaAsyncContext.class.getName());
		boolean coreUseParentHandlers = coreLogger.getUseParentHandlers();
		coreLogger.setUseParentHandlers(false);
		AtomicReference<Throwable> correlatedDiagnostic = new AtomicReference<>();
		AtomicReference<Throwable> sinkDiagnostic = new AtomicReference<>();
		Handler capture = new Handler()
		{
			@Override
			public void publish(LogRecord record)
			{
				if (record.getThrown() != null)
				{
					if (record.getMessage().contains("request_id=91")
							&& record.getMessage().contains("cycle_id="))
					{
						correlatedDiagnostic.set(record.getThrown());
					}
					if (record.getMessage().contains("phase=terminal-sink"))
					{
						sinkDiagnostic.set(record.getThrown());
					}
				}
			}

			@Override
			public void flush()
			{
			}

			@Override
			public void close()
			{
			}
		};
		coreLogger.addHandler(capture);
		try
		{
			CkartaAsyncCycleBinding binding =
					new CkartaAsyncCycleBinding(91L, 92L, 93L);
			RuntimeException sinkFailure =
					new IllegalStateException("terminal sink diagnostic test");
			IllegalArgumentException listenerFailure =
					new IllegalArgumentException("terminal listener diagnostic test");
			CkartaAsyncContext diagnosticContext = new CkartaAsyncContext(
					Runnable::run,
					(terminalEvent, error) ->
					{
						throw sinkFailure;
					},
					binding);
			diagnosticContext.addListener((terminalEvent, error) ->
			{
				throw listenerFailure;
			});
			diagnosticContext.timeout();
			assert diagnosticContext.state() == CkartaAsyncContext.State.COMPLETED;
			assert sinkDiagnostic.get() == sinkFailure;
			assert correlatedDiagnostic.get() == listenerFailure;
		}
		finally
		{
			coreLogger.removeHandler(capture);
			capture.close();
		}

		ExecutorService executor = Executors.newSingleThreadExecutor();
		try
		{
			AtomicInteger terminalCount = new AtomicInteger();
			AtomicInteger listenerCount = new AtomicInteger();
			AtomicReference<CkartaAsyncContext.TerminalEvent> event =
					new AtomicReference<>();

			CkartaAsyncContext context = new CkartaAsyncContext(
					executor,
					(terminalEvent, error) ->
					{
						event.set(terminalEvent);
						terminalCount.incrementAndGet();
					});
			context.addListener((terminalEvent, error) ->
					listenerCount.incrementAndGet());

			context.complete();

			assert context.state() == CkartaAsyncContext.State.COMPLETED;
			assert event.get() == CkartaAsyncContext.TerminalEvent.COMPLETE;
			assert terminalCount.get() == 1;
			assert listenerCount.get() == 1;

			boolean rejected = false;
			try
			{
				context.complete();
			}
			catch (IllegalStateException expected)
			{
				rejected = true;
			}
			assert rejected;

			context.timeout();
			assert terminalCount.get() == 1;
			assert listenerCount.get() == 1;
		}
		finally
		{
			executor.shutdownNow();
		}

		ExecutorService raceExecutor = Executors.newFixedThreadPool(2);
		try
		{
			AtomicInteger terminalCount = new AtomicInteger();
			AtomicInteger listenerCount = new AtomicInteger();
			AtomicReference<CkartaAsyncContext.TerminalEvent> event =
					new AtomicReference<>();

			CkartaAsyncContext context = new CkartaAsyncContext(
					raceExecutor,
					(terminalEvent, error) ->
					{
						event.set(terminalEvent);
						terminalCount.incrementAndGet();
					});
			context.addListener((terminalEvent, error) ->
					listenerCount.incrementAndGet());

			Thread completeThread = new Thread(() ->
			{
				try
				{
					context.complete();
				}
				catch (IllegalStateException ignored)
				{
				}
			});
			Thread timeoutThread = new Thread(context::timeout);
			completeThread.start();
			timeoutThread.start();
			completeThread.join();
			timeoutThread.join();

			assert terminalCount.get() == 1;
			assert listenerCount.get() == 1;
			assert context.state() == CkartaAsyncContext.State.COMPLETED;
			assert event.get() == CkartaAsyncContext.TerminalEvent.COMPLETE
					|| event.get() == CkartaAsyncContext.TerminalEvent.TIMEOUT;
		}
		finally
		{
			raceExecutor.shutdownNow();
		}

		AtomicReference<Throwable> taskDiagnostic = new AtomicReference<>();
		Handler taskCapture = new Handler()
		{
			@Override
			public void publish(LogRecord record)
			{
				if (record.getMessage().contains("phase=async-start-task"))
				{
					taskDiagnostic.set(record.getThrown());
				}
			}

			@Override
			public void flush()
			{
			}

			@Override
			public void close()
			{
			}
		};
		coreLogger.addHandler(taskCapture);
		ExecutorService asyncExecutor = Executors.newSingleThreadExecutor();
		try
		{
			AtomicInteger ran = new AtomicInteger();
			CkartaAsyncContext context = new CkartaAsyncContext(
					asyncExecutor,
					(terminalEvent, error) ->
					{
						if (terminalEvent == CkartaAsyncContext.TerminalEvent.ERROR)
						{
							ran.incrementAndGet();
						}
					});

			context.start(() ->
			{
				throw new IllegalStateException("async task failure");
			});

			for (int i = 0; i < 100 && context.state()
					!= CkartaAsyncContext.State.COMPLETED; i++)
			{
				Thread.sleep(5L);
			}

			assert context.state() == CkartaAsyncContext.State.COMPLETED;
			assert ran.get() == 1;
			assert taskDiagnostic.get() instanceof IllegalStateException;
			assert "async task failure".equals(taskDiagnostic.get().getMessage());
		}
		finally
		{
			asyncExecutor.shutdownNow();
			coreLogger.removeHandler(taskCapture);
			taskCapture.close();
		}


		/*
		 * A completed terminal outcome does not permit recycling while a
		 * previously admitted start task can still access this context.
		 */
		ExecutorService inFlightExecutor = Executors.newSingleThreadExecutor();
		try
		{
			CountDownLatch taskStarted = new CountDownLatch(1);
			CountDownLatch releaseTask = new CountDownLatch(1);
			CkartaAsyncContext inFlightContext = new CkartaAsyncContext(
					inFlightExecutor, (terminalEvent, error) -> { });
			inFlightContext.start(() ->
			{
				taskStarted.countDown();
				try
				{
					if (!releaseTask.await(5, TimeUnit.SECONDS))
					{
						throw new IllegalStateException("in-flight task release timed out");
					}
				}
				catch (InterruptedException error)
				{
					Thread.currentThread().interrupt();
				}
			});
			if (!taskStarted.await(5, TimeUnit.SECONDS))
			{
				throw new AssertionError("async start task did not begin");
			}
			inFlightContext.complete();
			boolean recycleRejectedWhileRunning = false;
			try
			{
				inFlightContext.recycle();
			}
			catch (IllegalStateException expected)
			{
				recycleRejectedWhileRunning = true;
			}
			assert recycleRejectedWhileRunning;
			releaseTask.countDown();
			inFlightExecutor.submit(inFlightContext::recycle)
					.get(5, TimeUnit.SECONDS);
			assert inFlightContext.state() == CkartaAsyncContext.State.RECYCLED;
		}
		finally
		{
			inFlightExecutor.shutdownNow();
		}

		/*
		 * ALREADY_SAME is a native duplicate decision, not permission for
		 * another Java caller to publish a local terminal transition.
		 */
		CkartaAsyncCycleBinding.NativeTerminalBridge alreadyClaimedBridge =
				new CkartaAsyncCycleBinding.NativeTerminalBridge()
				{
					@Override
					public int startCycle(long requestId, long ownerToken,
							long lifetimeToken, long cycleId)
					{
						return 0;
					}

					@Override
					public int tryTerminal(long requestId, long ownerToken,
							long lifetimeToken, long cycleId,
							CkartaAsyncContext.TerminalEvent terminalEvent)
					{
						return CkartaAsyncCycleBinding.NativeTerminalBridge.ALREADY_SAME;
					}
				};
		CkartaAsyncCycleBinding alreadyClaimedBinding =
				new CkartaAsyncCycleBinding(201L, 202L, 203L,
						alreadyClaimedBridge);
		AtomicInteger alreadyClaimedSinkCalls = new AtomicInteger();
		AtomicInteger alreadyClaimedListenerCalls = new AtomicInteger();
		CkartaAsyncContext alreadyClaimedContext = new CkartaAsyncContext(
				Runnable::run,
				(terminalEvent, error) -> alreadyClaimedSinkCalls.incrementAndGet(),
				alreadyClaimedBinding);
		alreadyClaimedContext.addListener(
				(terminalEvent, error) -> alreadyClaimedListenerCalls.incrementAndGet());
		alreadyClaimedContext.timeout();
		assert alreadyClaimedContext.state()
				== CkartaAsyncContext.State.TERMINAL_PENDING;
		assert alreadyClaimedSinkCalls.get() == 0;
		assert alreadyClaimedListenerCalls.get() == 0;
		assert alreadyClaimedBinding.isActive();
		boolean pendingTaskRejected = false;
		try
		{
			alreadyClaimedContext.start(() -> { });
		}
		catch (IllegalStateException expected)
		{
			pendingTaskRejected = true;
		}
		assert pendingTaskRejected;
		boolean pendingListenerRejected = false;
		try
		{
			alreadyClaimedContext.addListener((terminalEvent, failure) -> { });
		}
		catch (IllegalStateException expected)
		{
			pendingListenerRejected = true;
		}
		assert pendingListenerRejected;
		boolean pendingRecycleRejected = false;
		try
		{
			alreadyClaimedContext.recycle();
		}
		catch (IllegalStateException expected)
		{
			pendingRecycleRejected = true;
		}
		assert pendingRecycleRejected;

		/*
		 * The native bridge is called outside lifecycleLock, but its pending
		 * terminal decision must still close task/listener admission.
		 */
		CountDownLatch terminalGateEntered = new CountDownLatch(1);
		CountDownLatch releaseTerminalGate = new CountDownLatch(1);
		CkartaAsyncCycleBinding.NativeTerminalBridge blockedTerminalBridge =
				new CkartaAsyncCycleBinding.NativeTerminalBridge()
				{
					@Override
					public int startCycle(long requestId, long ownerToken,
							long lifetimeToken, long cycleId)
					{
						return 0;
					}

					@Override
					public int tryTerminal(long requestId, long ownerToken,
							long lifetimeToken, long cycleId,
							CkartaAsyncContext.TerminalEvent terminalEvent)
					{
						terminalGateEntered.countDown();
						try
						{
							if (!releaseTerminalGate.await(5, TimeUnit.SECONDS))
							{
								throw new IllegalStateException(
										"terminal gate release timed out");
							}
						}
						catch (InterruptedException failure)
						{
							Thread.currentThread().interrupt();
							throw new IllegalStateException(failure);
						}
						return CkartaAsyncCycleBinding.NativeTerminalBridge.CLAIMED;
					}
				};
		CkartaAsyncCycleBinding blockedBinding = new CkartaAsyncCycleBinding(
				204L, 205L, 206L, blockedTerminalBridge);
		AtomicInteger blockedTaskRuns = new AtomicInteger();
		CkartaAsyncContext blockedContext = new CkartaAsyncContext(
				Runnable::run,
				(terminalEvent, failure) -> { },
				blockedBinding);
		Thread blockedTerminalThread = new Thread(blockedContext::complete,
				"ckarta-terminal-arbitration");
		blockedTerminalThread.start();
		if (!terminalGateEntered.await(5, TimeUnit.SECONDS))
		{
			throw new AssertionError("native terminal arbitration did not start");
		}
		boolean startRejectedDuringArbitration = false;
		try
		{
			blockedContext.start(blockedTaskRuns::incrementAndGet);
		}
		catch (IllegalStateException expected)
		{
			startRejectedDuringArbitration = true;
		}
		boolean listenerRejectedDuringArbitration = false;
		try
		{
			blockedContext.addListener((terminalEvent, failure) -> { });
		}
		catch (IllegalStateException expected)
		{
			listenerRejectedDuringArbitration = true;
		}
		assert startRejectedDuringArbitration;
		assert listenerRejectedDuringArbitration;
		assert blockedTaskRuns.get() == 0;
		releaseTerminalGate.countDown();
		blockedTerminalThread.join(5000);
		assert !blockedTerminalThread.isAlive();
		assert blockedContext.state() == CkartaAsyncContext.State.COMPLETED;
		assert blockedTaskRuns.get() == 0;

		coreLogger.setUseParentHandlers(coreUseParentHandlers);
	}
}
