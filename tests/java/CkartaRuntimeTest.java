package org.ckarta.bootstrap;

import java.io.PrintStream;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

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

	private static Method requirePublicStaticMethod(String name,
			Class<?> returnType, Class<?>... parameterTypes) throws Exception
	{
		Method method = CkartaRuntime.class.getDeclaredMethod(
				name, parameterTypes);
		int modifiers = method.getModifiers();
		assert Modifier.isPublic(modifiers) : name + " must be public";
		assert Modifier.isStatic(modifiers) : name + " must be static";
		assert method.getReturnType() == returnType
				: name + " has an unexpected return type";
		return method;
	}

	private static void verifyJniEntrypointContract() throws Exception
	{
		requirePublicStaticMethod("start", void.class);
		requirePublicStaticMethod("stop", void.class);
		requirePublicStaticMethod("awaitStopped", boolean.class);
		requirePublicStaticMethod("dispatchAsync", int.class,
				long.class, long.class, long.class,
				java.nio.ByteBuffer.class, java.nio.ByteBuffer.class);

		Method publisher = CkartaRuntime.class.getDeclaredMethod(
				"publishCompletion",
				long.class, long.class, long.class, long.class, long.class,
				int.class);
		int modifiers = publisher.getModifiers();
		assert Modifier.isPrivate(modifiers);
		assert Modifier.isStatic(modifiers);
		assert Modifier.isNative(modifiers);
		assert publisher.getReturnType() == int.class;
		System.out.println("CKARTA_JAVA_JNI_ENTRYPOINT_CONTRACT_OK");
	}

	private static void verifyTaskErrorPropagation()
	{
		AssertionError original = new AssertionError("injected task Error");
		AtomicInteger observedStatus = new AtomicInteger(Integer.MAX_VALUE);
		boolean originalRethrown = false;
		try
		{
			CkartaRuntime.executeTask(501L, 502L, 503L,
					() -> { throw original; },
					(requestHandle, ownerToken, lifetimeToken, cycleId,
							result, status) ->
					{
						assert requestHandle == 501L;
						assert ownerToken == 502L;
						assert lifetimeToken == 503L;
						assert cycleId == 1L;
						assert result == 0L;
						observedStatus.set(status);
						return 0;
					});
		}
		catch (AssertionError actual)
		{
			originalRethrown = actual == original;
		}
		assert originalRethrown : "task Error must be rethrown unchanged";
		assert observedStatus.get() == Integer.MIN_VALUE
				: "native completion must receive the fatal Error status";

		AssertionError publicationFailureOriginal =
				new AssertionError("injected task Error with publisher failure");
		AtomicInteger failedPublicationStatus =
				new AtomicInteger(Integer.MAX_VALUE);
		boolean originalPreserved = false;
		try
		{
			CkartaRuntime.executeTask(601L, 602L, 603L,
					() -> { throw publicationFailureOriginal; },
					(requestHandle, ownerToken, lifetimeToken, cycleId,
							result, status) ->
					{
						failedPublicationStatus.set(status);
						return -1;
					});
		}
		catch (AssertionError actual)
		{
			originalPreserved = actual == publicationFailureOriginal;
			assert actual.getSuppressed().length == 1;
			assert actual.getSuppressed()[0] instanceof IllegalStateException;
		}
		assert originalPreserved
				: "publisher failure must not replace the original task Error";
		assert failedPublicationStatus.get() == Integer.MIN_VALUE;
		System.out.println("CKARTA_JAVA_TASK_ERROR_FATAL_PUBLISHED_OK");
	}

	public static void main(String[] args) throws Exception
	{
		verifyJniEntrypointContract();
		verifyTaskErrorPropagation();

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
