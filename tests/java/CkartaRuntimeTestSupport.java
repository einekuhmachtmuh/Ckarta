package org.ckarta.bootstrap;

import java.lang.reflect.Field;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

/** Test-only controls for deterministic JNI executor-rejection integration. */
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
}
