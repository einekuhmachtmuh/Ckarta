package org.ckarta.bootstrap;

import java.nio.ByteBuffer;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

import org.ckarta.connector.NativeRequest;

/**
 * Minimal Java-side bootstrap boundary used by the native startup smoke test.
 */
public final class CkartaRuntime
{
	private static final Object EXECUTOR_LOCK = new Object();
	private static final int EXECUTOR_QUEUE_CAPACITY = 16;
	static final int DISPATCH_ACCEPTED = 0;
	static final int DISPATCH_REJECTED = 1;
	static final int DISPATCH_FATAL_JAVA_ERROR = Integer.MIN_VALUE;

	@FunctionalInterface
	interface DispatchWork
	{
		long run();
	}

	@FunctionalInterface
	interface CompletionPublisher
	{
		int publish(long requestHandle, long ownerToken, long lifetimeToken,
				long cycleId, long result, int status);
	}

	private static boolean matchesAscii(ByteBuffer source, String expected)
	{
		ByteBuffer view = source.asReadOnlyBuffer();
		if (view.remaining() != expected.length())
		{
			return false;
		}
		for (int i = 0; i < expected.length(); i++)
		{
			if ((view.get() & 0xff) != expected.charAt(i))
			{
				return false;
			}
		}
		return true;
	}

	private static ThreadPoolExecutor executor;
	private static ThreadPoolExecutor stoppingExecutor;

	private CkartaRuntime()
	{
	}

	public static void start()
	{
		synchronized (EXECUTOR_LOCK)
		{
			if (executor == null)
			{
				if (stoppingExecutor != null)
				{
					throw new IllegalStateException(
							"previous Ckarta executor has not terminated");
				}
				executor = new ThreadPoolExecutor(
						1,
						1,
						0L,
						TimeUnit.MILLISECONDS,
						new ArrayBlockingQueue<>(EXECUTOR_QUEUE_CAPACITY),
						new ThreadPoolExecutor.AbortPolicy());
			}
		}
		System.out.println("CKARTA_JAVA_READY");
	}

	public static void stop()
	{
		synchronized (EXECUTOR_LOCK)
		{
			ThreadPoolExecutor currentExecutor = executor;
			executor = null;
			if (currentExecutor != null)
			{
				stoppingExecutor = currentExecutor;
				currentExecutor.shutdown();
			}
		}
	}

	/**
	 * Waits for the executor after native completion publishers have been
	 * closed. Queue closure is deliberately performed by the native owner
	 * between stop() and this method so tasks blocked in publishCompletion()
	 * can return before the JVM is destroyed.
	 *
	 * @return true only after every executor worker has terminated
	 */
	public static boolean awaitStopped()
	{
		ThreadPoolExecutor currentExecutor;
		synchronized (EXECUTOR_LOCK)
		{
			currentExecutor = stoppingExecutor;
		}

		if (currentExecutor == null)
		{
			return true;
		}

		try
		{
			if (!currentExecutor.awaitTermination(5, TimeUnit.SECONDS))
			{
				currentExecutor.shutdownNow();
				if (!currentExecutor.awaitTermination(5, TimeUnit.SECONDS))
				{
					return false;
				}
			}
		}
		catch (InterruptedException exception)
		{
			currentExecutor.shutdownNow();
			Thread.currentThread().interrupt();
			return false;
		}

		synchronized (EXECUTOR_LOCK)
		{
			if (stoppingExecutor != currentExecutor
					|| !currentExecutor.isTerminated())
			{
				return false;
			}
			stoppingExecutor = null;
		}

		System.out.println("CKARTA_JAVA_STOP");
		return true;
	}

	/**
	 * Execute one accepted task, publishing exactly one completion status.
	 * RuntimeException remains an application failure. Error is reported as
	 * a fatal native-runtime condition and is rethrown after publication.
	 */
	static void executeTask(long requestHandle, long ownerToken,
			long lifetimeToken, DispatchWork work, CompletionPublisher publisher)
	{
		long result = 0L;
		int status = 0;
		Error taskError = null;

		try
		{
			result = work.run();
		}
		catch (RuntimeException exception)
		{
			status = -1;
			System.err.printf(
					"CKARTA_JAVA_TASK_EXCEPTION request=%d type=%s message=%s%n",
					requestHandle,
					exception.getClass().getName(),
					String.valueOf(exception.getMessage()));
			exception.printStackTrace(System.err);
		}
		catch (Error error)
		{
			status = DISPATCH_FATAL_JAVA_ERROR;
			taskError = error;
		}

		int publishStatus;
		try
		{
			publishStatus = publisher.publish(
					requestHandle, ownerToken, lifetimeToken, 1L, result, status);
		}
		catch (RuntimeException | Error publishFailure)
		{
			if (taskError == null)
			{
				throw publishFailure;
			}
			if (publishFailure != taskError)
			{
				taskError.addSuppressed(publishFailure);
			}
			throw taskError;
		}

		if (publishStatus != 0 && publishStatus != 2)
		{
			IllegalStateException publishFailure = new IllegalStateException(
					"native completion publication failed: " + publishStatus);
			if (taskError != null)
			{
				taskError.addSuppressed(publishFailure);
				throw taskError;
			}
			throw publishFailure;
		}

		if (taskError != null)
		{
			/* Do not swallow Error: native observes FATAL, executor sees Error. */
			throw taskError;
		}
	}

	/**
	 * @return DISPATCH_ACCEPTED when the executor owns the task, or
	 *         DISPATCH_REJECTED when the runtime is stopped or the bounded
	 *         executor refuses the task. Rejection publishes no completion;
	 *         the native submitter owns the request failure transition.
	 */
	public static int dispatchAsync(long requestHandle, long ownerToken,
		long lifetimeToken, ByteBuffer metadata, ByteBuffer data)
	{
		ThreadPoolExecutor currentExecutor;
		synchronized (EXECUTOR_LOCK)
		{
			currentExecutor = executor;
		}

		if (currentExecutor == null)
		{
			System.err.printf(
					"CKARTA_JAVA_TASK_REJECTED request=%d reason=runtime-not-running%n",
					requestHandle);
			return DISPATCH_REJECTED;
		}

		try
		{
			currentExecutor.execute(() -> executeTask(
					requestHandle, ownerToken, lifetimeToken,
					() ->
					{
						NativeRequest request = new NativeRequest(
								requestHandle,
								metadata == null
										? ByteBuffer.allocateDirect(0) : metadata,
								data == null
										? ByteBuffer.allocateDirect(0) : data);
						if (request.metadata().remaining() != 0)
						{
							ByteBuffer target = request.targetBytes();
							if (!matchesAscii(request.methodBytes(), "GET")
									|| !matchesAscii(request.protocolBytes(), "HTTP/1.1")
									|| target.remaining() < 1
									|| request.connectionCloseRequired())
							{
								throw new IllegalArgumentException(
										"invalid native HTTP request metadata");
							}
						}

						long workResult = request.handle()
								+ request.data().remaining();
						if (request.metadata().remaining() != 0)
						{
							workResult += request.targetBytes().remaining();
						}
						return workResult;
					},
					CkartaRuntime::publishCompletion));
		}
		catch (RejectedExecutionException exception)
		{
			System.err.printf(
					"CKARTA_JAVA_TASK_REJECTED request=%d type=%s message=%s%n",
					requestHandle,
					exception.getClass().getName(),
					String.valueOf(exception.getMessage()));
			return DISPATCH_REJECTED;
		}
		return DISPATCH_ACCEPTED;
	}

	private static native int publishCompletion(long requestHandle,
		long ownerToken, long lifetimeToken,
		long cycleId, long result, int status);
}
