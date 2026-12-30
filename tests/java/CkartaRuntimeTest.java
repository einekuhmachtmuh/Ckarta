package org.ckarta.bootstrap;

import java.lang.reflect.Field;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

/**
 * Exercises executor admission and termination without loading the native
 * completion publisher. The reflected executor reference is test-only.
 */
public final class CkartaRuntimeTest
{
	private CkartaRuntimeTest()
	{
	}

	private static ThreadPoolExecutor currentExecutor() throws Exception
	{
		Field field = CkartaRuntime.class.getDeclaredField("executor");
		field.setAccessible(true);
		return (ThreadPoolExecutor)field.get(null);
	}

	public static void main(String[] args) throws Exception
	{
		CountDownLatch taskStarted = new CountDownLatch(1);
		CountDownLatch releaseTask = new CountDownLatch(1);

		CkartaRuntime.start();
		ThreadPoolExecutor first = currentExecutor();
		assert first != null;
		first.execute(() ->
		{
			taskStarted.countDown();
			try
			{
				if (!releaseTask.await(5, TimeUnit.SECONDS))
				{
					throw new AssertionError("test task release timed out");
				}
			}
			catch (InterruptedException exception)
			{
				Thread.currentThread().interrupt();
			}
		});
		assert taskStarted.await(5, TimeUnit.SECONDS);

		CkartaRuntime.stop();
		assert first.isShutdown();
		assert !first.isTerminated();

		boolean restartRejected = false;
		try
		{
			CkartaRuntime.start();
		}
		catch (IllegalStateException expected)
		{
			restartRejected = true;
		}
		assert restartRejected;

		releaseTask.countDown();
		assert CkartaRuntime.awaitStopped();
		assert first.isTerminated();

		CkartaRuntime.start();
		CkartaRuntime.stop();
		assert CkartaRuntime.awaitStopped();
		System.out.println("CKARTA_RUNTIME_LIFECYCLE_OK");
	}
}
