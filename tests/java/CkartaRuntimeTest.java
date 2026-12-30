package org.ckarta.bootstrap;

import java.io.PrintStream;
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

		/*
		 * Saturate the single-worker executor and its bounded queue. A rejected
		 * native dispatch must return immediately without calling the native
		 * completion publisher from this submitting Java thread.
		 */
		CkartaRuntime.start();
		ThreadPoolExecutor saturated = currentExecutor();
		assert saturated != null;
		CountDownLatch saturatedTaskStarted = new CountDownLatch(1);
		CountDownLatch releaseSaturatedTask = new CountDownLatch(1);
		saturated.execute(() ->
		{
			saturatedTaskStarted.countDown();
			try
			{
				if (!releaseSaturatedTask.await(30, TimeUnit.SECONDS))
				{
					throw new AssertionError("saturated task release timed out");
				}
			}
			catch (InterruptedException exception)
			{
				Thread.currentThread().interrupt();
			}
		});
		boolean rejectionReturned = false;
		try
		{
			assert saturatedTaskStarted.await(5, TimeUnit.SECONDS);
			int availableQueueSlots = saturated.getQueue().remainingCapacity();
			assert availableQueueSlots > 0;
			for (int i = 0; i < availableQueueSlots; i++)
			{
				saturated.execute(() -> { });
			}
			assert saturated.getQueue().remainingCapacity() == 0;
			rejectionReturned = CkartaRuntime.dispatchAsync(
					123L, 1L, 2L, null, null)
					== CkartaRuntime.DISPATCH_REJECTED;
		}
		finally
		{
			releaseSaturatedTask.countDown();
			CkartaRuntime.stop();
		}
		assert rejectionReturned;
		assert CkartaRuntime.awaitStopped();
		assert saturated.isTerminated();

		/*
		 * Simulate a failure after start() has installed the executor but
		 * before the Java bootstrap call can report success.
		 */
		PrintStream previousOut = System.out;
		PrintStream failingOut = new PrintStream(
				java.io.OutputStream.nullOutputStream())
		{
			@Override
			public void println(String value)
			{
				throw new IllegalStateException("injected start publication failure");
			}
		};
		boolean partialStartFailed = false;
		try
		{
			System.setOut(failingOut);
			CkartaRuntime.start();
		}
		catch (IllegalStateException expected)
		{
			partialStartFailed = true;
		}
		finally
		{
			System.setOut(previousOut);
			failingOut.close();
		}
		assert partialStartFailed;
		ThreadPoolExecutor partialStartExecutor = currentExecutor();
		assert partialStartExecutor != null;
		assert !partialStartExecutor.isShutdown();
		CkartaRuntime.stop();
		assert partialStartExecutor.isShutdown();
		assert CkartaRuntime.awaitStopped();
		assert partialStartExecutor.isTerminated();
		System.out.println("CKARTA_JAVA_PARTIAL_START_ROLLBACK_OK");

		CkartaRuntime.start();
		CkartaRuntime.stop();
		assert CkartaRuntime.awaitStopped();
		System.out.println("CKARTA_RUNTIME_LIFECYCLE_OK");
	}
}
