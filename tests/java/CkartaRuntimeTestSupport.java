package org.ckarta.bootstrap;

import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

/** Test-only controls for deterministic JNI executor/rejection integration. */
public final class CkartaRuntimeTestSupport
{
	private static CountDownLatch saturatedTaskRelease;

	private CkartaRuntimeTestSupport()
	{
	}

	private static ThreadPoolExecutor currentExecutor()
	{
		try
		{
			Field field = CkartaRuntime.class.getDeclaredField("executor");
			field.setAccessible(true);
			return (ThreadPoolExecutor)field.get(null);
		}
		catch (ReflectiveOperationException exception)
		{
			throw new IllegalStateException("cannot inspect Ckarta executor",
					exception);
		}
	}

	public static void saturateExecutor()
	{
		ThreadPoolExecutor current = currentExecutor();
		CountDownLatch taskStarted = new CountDownLatch(1);
		CountDownLatch releaseTask = new CountDownLatch(1);

		if (current == null || saturatedTaskRelease != null)
		{
			throw new IllegalStateException("executor is unavailable or already saturated");
		}

		current.execute(() ->
		{
			taskStarted.countDown();
			try
			{
				if (!releaseTask.await(30, TimeUnit.SECONDS))
				{
					throw new AssertionError("saturated executor task release timed out");
				}
			}
			catch (InterruptedException exception)
			{
				Thread.currentThread().interrupt();
			}
		});

		try
		{
			if (!taskStarted.await(5, TimeUnit.SECONDS))
			{
				throw new IllegalStateException("executor worker did not start");
			}
			int availableSlots = current.getQueue().remainingCapacity();
			if (availableSlots <= 0)
			{
				throw new IllegalStateException("executor queue was not initially available");
			}
			for (int i = 0; i < availableSlots; i++)
			{
				current.execute(() -> { });
			}
			if (current.getQueue().remainingCapacity() != 0)
			{
				throw new IllegalStateException("executor queue did not reach capacity");
			}
			saturatedTaskRelease = releaseTask;
			System.out.println("CKARTA_JAVA_EXECUTOR_SATURATED");
		}
		catch (InterruptedException exception)
		{
			releaseTask.countDown();
			Thread.currentThread().interrupt();
			throw new IllegalStateException("executor saturation was interrupted",
					exception);
		}
		catch (RuntimeException | Error exception)
		{
			releaseTask.countDown();
			throw exception;
		}
	}

	public static void releaseSaturatedExecutor()
	{
		CountDownLatch releaseTask = saturatedTaskRelease;
		saturatedTaskRelease = null;
		if (releaseTask != null)
		{
			releaseTask.countDown();
		}
		System.out.println("CKARTA_JAVA_EXECUTOR_RELEASED");
	}

	private static int publishThroughRegisteredNativeMethod(long requestHandle,
			long ownerToken, long lifetimeToken, long cycleId, long result,
			int status)
	{
		try
		{
			Method publisher = CkartaRuntime.class.getDeclaredMethod(
					"publishCompletion",
					long.class, long.class, long.class, long.class, long.class,
					int.class);
			publisher.setAccessible(true);
			return ((Integer)publisher.invoke(null, requestHandle, ownerToken,
					lifetimeToken, cycleId, result, status)).intValue();
		}
		catch (InvocationTargetException exception)
		{
			Throwable cause = exception.getCause();
			if (cause instanceof RuntimeException)
			{
				throw (RuntimeException)cause;
			}
			if (cause instanceof Error)
			{
				throw (Error)cause;
			}
			throw new IllegalStateException("native completion publisher failed",
					cause);
		}
		catch (ReflectiveOperationException exception)
		{
			throw new IllegalStateException(
					"cannot invoke registered native completion publisher",
					exception);
		}
	}

	/**
	 * Submit a task which throws Error and uses the actual registered JNI
	 * native publisher. The native caller observes the completion record.
	 */
	public static void submitFatalErrorTask(long requestHandle,
			long ownerToken, long lifetimeToken)
	{
		ThreadPoolExecutor current = currentExecutor();
		if (current == null)
		{
			throw new IllegalStateException("executor is not running");
		}
		current.execute(() -> CkartaRuntime.executeTask(
				requestHandle, ownerToken, lifetimeToken,
				() ->
				{
					throw new AssertionError("injected end-to-end task Error");
				},
				CkartaRuntimeTestSupport::publishThroughRegisteredNativeMethod));
	}
}
