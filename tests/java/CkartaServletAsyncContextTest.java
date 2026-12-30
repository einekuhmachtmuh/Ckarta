package org.ckarta.servlet;

import java.io.IOException;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Executor;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.Consumer;
import java.util.logging.Handler;
import java.util.logging.LogRecord;
import java.util.logging.Logger;

import jakarta.servlet.AsyncListener;
import jakarta.servlet.ReadListener;
import jakarta.servlet.ServletRequest;
import jakarta.servlet.ServletResponse;

public final class CkartaServletAsyncContextTest
{
	private CkartaServletAsyncContextTest()
	{
	}

	private static Object defaultValue(Class<?> type)
	{
		if (!type.isPrimitive())
		{
			return null;
		}
		if (type == boolean.class)
		{
			return false;
		}
		if (type == byte.class)
		{
			return (byte) 0;
		}
		if (type == short.class)
		{
			return (short) 0;
		}
		if (type == int.class)
		{
			return 0;
		}
		if (type == long.class)
		{
			return 0L;
		}
		if (type == float.class)
		{
			return 0.0f;
		}
		if (type == double.class)
		{
			return 0.0d;
		}
		if (type == char.class)
		{
			return '\0';
		}
		throw new AssertionError("unsupported primitive: " + type);
	}

	private static <T> T mock(Class<T> type)
	{
		return type.cast(Proxy.newProxyInstance(
				type.getClassLoader(),
				new Class<?>[] { type },
				(proxy, method, args) -> defaultValue(method.getReturnType())));
	}

	private static boolean listenerLockAvailableDuringCallback(
			CkartaServletInputStream stream)
	{
		try
		{
			Field field = CkartaServletInputStream.class.getDeclaredField("listenerLock");
			field.setAccessible(true);
			Object monitor = field.get(stream);
			CountDownLatch acquired = new CountDownLatch(1);
			Thread contender = new Thread(() ->
			{
				synchronized (monitor)
				{
					acquired.countDown();
				}
			}, "ckarta-listener-lock-probe");
			contender.setDaemon(true);
			contender.start();
			return acquired.await(1, TimeUnit.SECONDS);
		}
		catch (InterruptedException error)
		{
			Thread.currentThread().interrupt();
			throw new AssertionError("interrupted while inspecting listener callback lock", error);
		}
		catch (ReflectiveOperationException error)
		{
			throw new AssertionError("could not inspect listener callback lock", error);
		}
	}

	private static void assertTrue(boolean value, String message)
	{
		if (!value)
		{
			throw new AssertionError(message);
		}
	}

	private static void assertEquals(int expected, int actual, String message)
	{
		if (expected != actual)
		{
			throw new AssertionError(message + ": expected=" + expected + " actual=" + actual);
		}
	}

	private static final class BodySource implements CkartaServletInputStream.BodySource
	{
		private final byte[] data;
		private int position;
		private boolean available;
		private boolean eof;
		private Runnable readyListener;
		private Consumer<Throwable> errorListener;
		private IOException error;
		private final AtomicInteger closeCalls = new AtomicInteger();

		BodySource(byte[] data)
		{
			this.data = data;
			available = data.length > 0;
			eof = data.length == 0;
		}

		@Override
		public int read(ByteBuffer destination, boolean blocking) throws IOException
		{
			if (error != null)
			{
				throw error;
			}
			if (!available)
			{
				return eof ? EOF : WOULD_BLOCK;
			}
			int count = Math.min(destination.remaining(), data.length - position);
			destination.put(data, position, count);
			position += count;
			if (position == data.length)
			{
				available = false;
				eof = true;
			}
			return DATA;
		}

		@Override
		public boolean isReady()
		{
			return available || eof;
		}

		@Override
		public boolean isFinished()
		{
			return eof && !available;
		}

		@Override
		public void setReadInterest(Runnable onReady)
		{
			readyListener = onReady;
		}

		@Override
		public void setErrorInterest(Consumer<Throwable> onError)
		{
			errorListener = onError;
		}

		@Override
		public void close()
		{
			closeCalls.incrementAndGet();
		}

		void makeAvailable()
		{
			available = true;
			if (readyListener != null)
			{
				readyListener.run();
			}
		}

		void fail(IOException failure)
		{
			error = failure;
			if (errorListener != null)
			{
				errorListener.accept(failure);
			}
		}
	}



	private static final class RejectAfterFirstExecutor implements Executor
	{
		private final RejectedExecutionException rejection =
				new RejectedExecutionException("queued callback executor rejection");
		private Runnable firstTask;
		private boolean rejectSubsequent;

		@Override
		public synchronized void execute(Runnable task)
		{
			if (rejectSubsequent)
			{
				throw rejection;
			}
			if (firstTask != null)
			{
				throw new AssertionError("unexpected second accepted callback submission");
			}
			firstTask = task;
		}

		synchronized void rejectSubsequent()
		{
			rejectSubsequent = true;
		}

		void runFirst()
		{
			Runnable task;
			synchronized (this)
			{
				task = firstTask;
				firstTask = null;
			}
			if (task == null)
			{
				throw new AssertionError("no accepted callback dispatch to run");
			}
			task.run();
		}

		RejectedExecutionException rejection()
		{
			return rejection;
		}
	}

	private static void scheduleAllDataReadForTest(CkartaServletInputStream stream)
	{
		try
		{
			Method method = CkartaServletInputStream.class.getDeclaredMethod(
					"scheduleAllDataRead");
			method.setAccessible(true);
			method.invoke(stream);
		}
		catch (ReflectiveOperationException error)
		{
			throw new AssertionError("could not queue all-data callback", error);
		}
	}

	private static boolean atomicFlag(
			CkartaServletInputStream stream, String fieldName)
	{
		try
		{
			Field field = CkartaServletInputStream.class.getDeclaredField(fieldName);
			field.setAccessible(true);
			return ((AtomicBoolean) field.get(stream)).get();
		}
		catch (ReflectiveOperationException error)
		{
			throw new AssertionError("could not inspect callback state " + fieldName, error);
		}
	}

	private static int callbackQueueSize(CkartaServletInputStream stream)
	{
		try
		{
			Field field = CkartaServletInputStream.class.getDeclaredField("callbackQueue");
			field.setAccessible(true);
			return ((java.util.Deque<?>) field.get(stream)).size();
		}
		catch (ReflectiveOperationException error)
		{
			throw new AssertionError("could not inspect callback queue", error);
		}
	}

	private static boolean callbackQueueRunning(CkartaServletInputStream stream)
	{
		try
		{
			Field field = CkartaServletInputStream.class.getDeclaredField(
					"callbackQueueRunning");
			field.setAccessible(true);
			return field.getBoolean(stream);
		}
		catch (ReflectiveOperationException error)
		{
			throw new AssertionError("could not inspect callback queue state", error);
		}
	}

	private static final class CloseAwareBodySource
			implements CkartaServletInputStream.BodySource
	{
		private final Object lifecycleLock = new Object();
		private final AtomicInteger closeCalls = new AtomicInteger();
		private final AtomicBoolean released = new AtomicBoolean();
		private int activeReads;
		private boolean closeRequested;
		private final CountDownLatch readEntered = new CountDownLatch(1);
		private final CountDownLatch cancelRequested = new CountDownLatch(1);
		private final CountDownLatch cancelObserved = new CountDownLatch(1);
		private final CountDownLatch allowReadExit = new CountDownLatch(1);
		private final CountDownLatch readExited = new CountDownLatch(1);

		@Override
		public int read(ByteBuffer destination, boolean blocking) throws IOException
		{
			synchronized (lifecycleLock)
			{
				if (closeRequested || released.get())
				{
					throw new IOException("body source is closed");
				}
				activeReads++;
			}
			readEntered.countDown();
			try
			{
				if (!cancelRequested.await(5, TimeUnit.SECONDS))
				{
					throw new IOException("close did not cancel the read");
				}
				cancelObserved.countDown();
				if (!allowReadExit.await(5, TimeUnit.SECONDS))
				{
					throw new IOException("test did not release the cancelled read");
				}
				throw new IOException("body source closed");
			}
			catch (InterruptedException error)
			{
				Thread.currentThread().interrupt();
				throw new IOException("read interrupted", error);
			}
			finally
			{
				synchronized (lifecycleLock)
				{
					activeReads--;
					if (activeReads == 0)
					{
						readExited.countDown();
					}
				}
			}
		}

		@Override
		public boolean isReady()
		{
			return false;
		}

		@Override
		public boolean isFinished()
		{
			return false;
		}

		@Override
		public void setReadInterest(Runnable onReady)
		{
		}

		@Override
		public void setErrorInterest(Consumer<Throwable> onError)
		{
		}

		@Override
		public void close() throws IOException
		{
			closeCalls.incrementAndGet();
			boolean waitForRead;
			synchronized (lifecycleLock)
			{
				closeRequested = true;
				cancelRequested.countDown();
				waitForRead = activeReads != 0;
			}
			if (waitForRead)
			{
				try
				{
					if (!readExited.await(5, TimeUnit.SECONDS))
					{
						throw new IOException("close timed out waiting for active read");
					}
				}
				catch (InterruptedException error)
				{
					Thread.currentThread().interrupt();
					throw new IOException("close interrupted", error);
				}
			}
			synchronized (lifecycleLock)
			{
				if (activeReads != 0)
				{
					throw new IOException("source read remained active after close");
				}
				released.set(true);
			}
		}
	}

	public static void main(String[] args) throws Exception
	{
		Executor executor = Runnable::run;
		ServletRequest request = mock(ServletRequest.class);
		ServletResponse response = mock(ServletResponse.class);
		AtomicInteger completeCount = new AtomicInteger();
		AtomicReference<Throwable> error = new AtomicReference<>();

		Logger servletLogger = Logger.getLogger(
				CkartaServletAsyncContext.class.getName());
		boolean servletUseParentHandlers = servletLogger.getUseParentHandlers();
		servletLogger.setUseParentHandlers(false);
		AtomicReference<Throwable> listenerDiagnostic = new AtomicReference<>();
		Handler listenerHandler = new Handler()
		{
			@Override
			public void publish(LogRecord record)
			{
				if (record.getThrown() != null
						&& record.getMessage().contains("request_id=101"))
				{
					listenerDiagnostic.set(record.getThrown());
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
		servletLogger.addHandler(listenerHandler);
		CkartaAsyncCycleBinding asyncBinding =
				new CkartaAsyncCycleBinding(101L, 102L, 103L);
		CkartaAsyncContext core = new CkartaAsyncContext(
				executor,
				(event, throwable) ->
				{
					completeCount.incrementAndGet();
					error.set(throwable);
				},
				asyncBinding);
		CkartaServletAsyncContext context = new CkartaServletAsyncContext(
				core, request, response, true);

		assert context.getRequest() == request;
		assert context.getResponse() == response;
		assert context.hasOriginalRequestAndResponse();
		assert context.getTimeout() == 30_000L;

		context.setTimeout(0L);
		assert context.getTimeout() == 0L;

		AtomicInteger listenerCount = new AtomicInteger();
		AsyncListener listener = new AsyncListener()
		{
			@Override
			public void onComplete(jakarta.servlet.AsyncEvent event)
					throws IOException
			{
				listenerCount.incrementAndGet();
				throw new IOException("async listener diagnostic test");
			}

			@Override
			public void onTimeout(jakarta.servlet.AsyncEvent event)
			{
			}

			@Override
			public void onError(jakarta.servlet.AsyncEvent event)
			{
			}

			@Override
			public void onStartAsync(jakarta.servlet.AsyncEvent event)
			{
			}
		};

		context.addListener(listener);
		context.complete();

		assert completeCount.get() == 1;
		assert listenerCount.get() == 1;
		assert error.get() == null;
		assert listenerDiagnostic.get() instanceof IOException;
		assert listenerDiagnostic.get().getMessage().equals(
				"async listener diagnostic test");
		servletLogger.removeHandler(listenerHandler);
		listenerHandler.close();
		servletLogger.setUseParentHandlers(servletUseParentHandlers);

		boolean timeoutRejected = false;
		try
		{
			context.setTimeout(1000L);
		}
		catch (IllegalStateException expected)
		{
			timeoutRejected = true;
		}
		assert timeoutRejected;

		boolean requestRejected = false;
		try
		{
			context.getRequest();
		}
		catch (IllegalStateException expected)
		{
			requestRejected = true;
		}
		assert requestRejected;

		boolean dispatchRejected = false;
		try
		{
			context.dispatch();
		}
		catch (UnsupportedOperationException expected)
		{
			dispatchRejected = true;
		}
		assert dispatchRejected;

		BodySource source = new BodySource("abc".getBytes(StandardCharsets.US_ASCII));
		CkartaServletInputStream stream =
				new CkartaServletInputStream(source, executor, true);
		AtomicInteger dataCallbacks = new AtomicInteger();
		AtomicInteger allDataCallbacks = new AtomicInteger();
		AtomicReference<Throwable> streamError = new AtomicReference<>();
		AtomicBoolean dataCallbackLockFree = new AtomicBoolean();
		AtomicBoolean allDataCallbackLockFree = new AtomicBoolean();
		stream.setReadListener(new ReadListener()
		{
			@Override
			public void onDataAvailable() throws IOException
			{
				dataCallbacks.incrementAndGet();
				dataCallbackLockFree.set(
						listenerLockAvailableDuringCallback(stream));
				ByteBuffer buffer = ByteBuffer.allocate(3);
				int initialPosition = buffer.position();
				int initialLimit = buffer.limit();
				assertEquals(3, stream.read(buffer), "non-blocking callback read length");
				assertEquals(initialPosition, buffer.position(), "ServletInputStream position");
				assertEquals(initialPosition + 3, buffer.limit(), "ServletInputStream limit");
				assertTrue(initialLimit == buffer.capacity(), "test buffer capacity");
			}

			@Override
			public void onAllDataRead()
			{
				allDataCallbacks.incrementAndGet();
				allDataCallbackLockFree.set(
						listenerLockAvailableDuringCallback(stream));
			}

			@Override
			public void onError(Throwable throwable)
			{
				streamError.set(throwable);
			}
		});
		assertEquals(1, dataCallbacks.get(), "initial data callback");
		assertEquals(1, allDataCallbacks.get(), "all-data callback");
		assertTrue(streamError.get() == null, "unexpected stream error");
		assertTrue(dataCallbackLockFree.get(),
				"onDataAvailable must run without listenerLock");
		assertTrue(allDataCallbackLockFree.get(),
				"onAllDataRead must run without listenerLock");

		BodySource waitingSource = new BodySource("xyz".getBytes(StandardCharsets.US_ASCII));
		waitingSource.available = false;
		waitingSource.eof = false;
		CkartaServletInputStream waiting =
				new CkartaServletInputStream(waitingSource, executor, true);
		AtomicInteger waitingCallbacks = new AtomicInteger();
		waiting.setReadListener(new ReadListener()
		{
			@Override
			public void onDataAvailable()
			{
				waitingCallbacks.incrementAndGet();
			}

			@Override
			public void onAllDataRead()
			{
			}

			@Override
			public void onError(Throwable throwable)
			{
				throw new AssertionError(throwable);
			}
		});
		assertTrue(!waiting.isReady(), "waiting stream must be non-ready");

		/*
		 * A readiness observation grants a read permit only to the observing
		 * thread; it must not authorize a concurrent reader on another thread.
		 */
		BodySource permitSource = new BodySource(
				"p".getBytes(StandardCharsets.US_ASCII));
		CkartaServletInputStream permitStream =
				new CkartaServletInputStream(permitSource, executor, true);
		permitStream.setReadListener(new ReadListener()
		{
			@Override
			public void onDataAvailable()
			{
			}

			@Override
			public void onAllDataRead()
			{
			}

			@Override
			public void onError(Throwable throwable)
			{
				throw new AssertionError(throwable);
			}
		});
		assertTrue(permitStream.isReady(), "permit source should be ready");
		AtomicBoolean foreignReadRejected = new AtomicBoolean();
		Thread foreignReader = new Thread(() ->
		{
			try
			{
				permitStream.read();
			}
			catch (IllegalStateException expected)
			{
				foreignReadRejected.set(true);
			}
			catch (IOException failure)
			{
				throw new AssertionError(failure);
			}
		}, "ckarta-foreign-read-permit");
		foreignReader.start();
		foreignReader.join(5000);
		assertTrue(!foreignReader.isAlive(), "foreign reader should terminate");
		assertTrue(foreignReadRejected.get(),
				"readiness permit must not cross threads");
		assertTrue(permitStream.read() == 'p',
				"the thread holding the readiness permit can consume the byte");

		boolean illegalRead = false;
		try
		{
			waiting.read();
		}
		catch (IllegalStateException expected)
		{
			illegalRead = true;
		}
		assertTrue(illegalRead, "read without readiness must fail");
		waitingSource.makeAvailable();
		assertEquals(1, waitingCallbacks.get(), "readiness callback count");

		AtomicInteger bodySourceDiagnosticCount = new AtomicInteger();
		BodySource errorSource = new BodySource("e".getBytes(StandardCharsets.US_ASCII));
		CkartaServletInputStream errored =
				new CkartaServletInputStream(errorSource, executor, true,
						(phase, failure) -> bodySourceDiagnosticCount.incrementAndGet());
		AtomicReference<Throwable> errorCallback = new AtomicReference<>();
		AtomicBoolean errorCallbackLockFree = new AtomicBoolean();
		errored.setReadListener(new ReadListener()
		{
			@Override
			public void onDataAvailable()
			{
			}

			@Override
			public void onAllDataRead()
			{
			}

			@Override
			public void onError(Throwable throwable)
			{
				errorCallback.set(throwable);
				errorCallbackLockFree.set(
						listenerLockAvailableDuringCallback(errored));
			}
		});
		assertTrue(errored.isReady(), "ready source grants a read permit");
		errorSource.fail(new IOException("boom"));
		assertTrue(errorCallback.get() != null, "error callback expected");
		boolean stalePermitReadRejected = false;
		try
		{
			errored.read();
		}
		catch (IOException expected)
		{
			stalePermitReadRejected = "boom".equals(expected.getMessage());
		}
		assertTrue(stalePermitReadRejected,
				"a prior readiness permit must not allow reads after terminal source error");
		assertTrue(errorCallbackLockFree.get(),
				"onError must run without listenerLock");
		assertTrue("boom".equals(errorCallback.get().getMessage()), "source error must propagate");
		assertEquals(1, bodySourceDiagnosticCount.get(), "BodySource diagnostic count");
		errorSource.fail(new IOException("later"));
		assertTrue("boom".equals(errorCallback.get().getMessage()), "terminal error must be stable");



		BodySource callbackFailureSource = new BodySource(new byte[0]);
		AtomicReference<Throwable> readListenerDiagnostic = new AtomicReference<>();
		CkartaServletInputStream callbackFailureStream =
				new CkartaServletInputStream(callbackFailureSource, executor, true,
						(phase, failure) ->
						{
							if ("ReadListener.onError".equals(phase))
							{
								readListenerDiagnostic.set(failure);
							}
						});
		RuntimeException readListenerFailure =
				new IllegalStateException("read listener diagnostic test");
		callbackFailureStream.setReadListener(new ReadListener()
		{
			@Override
			public void onDataAvailable()
			{
			}

			@Override
			public void onAllDataRead()
			{
			}

			@Override
			public void onError(Throwable throwable)
			{
				throw readListenerFailure;
			}
		});
		callbackFailureStream.notifyBodyError(new IOException("source failure"));
		assert readListenerDiagnostic.get() == readListenerFailure;

		/*
		 * A multi-thread executor must not overlap ReadListener callbacks,
		 * even when a source error arrives while onDataAvailable is running.
		 */
		ExecutorService concurrentExecutor = Executors.newFixedThreadPool(2);
		BodySource concurrentSource = new BodySource(
				"q".getBytes(StandardCharsets.US_ASCII));
		CkartaServletInputStream concurrentStream =
				new CkartaServletInputStream(concurrentSource, concurrentExecutor, true,
						(phase, failure) -> bodySourceDiagnosticCount.incrementAndGet());
		CountDownLatch dataEntered = new CountDownLatch(1);
		CountDownLatch releaseData = new CountDownLatch(1);
		CountDownLatch errorCallbackDone = new CountDownLatch(1);
		AtomicBoolean dataCallbackRunning = new AtomicBoolean();
		AtomicBoolean callbackOverlap = new AtomicBoolean();
		try
		{
			concurrentStream.setReadListener(new ReadListener()
			{
				@Override
				public void onDataAvailable()
				{
					if (!dataCallbackRunning.compareAndSet(false, true))
					{
						callbackOverlap.set(true);
					}
					dataEntered.countDown();
					try
					{
						if (!releaseData.await(5, TimeUnit.SECONDS))
						{
							callbackOverlap.set(true);
						}
					}
					catch (InterruptedException error)
					{
						Thread.currentThread().interrupt();
						callbackOverlap.set(true);
					}
					finally
					{
						dataCallbackRunning.set(false);
					}
				}

				@Override
				public void onAllDataRead()
				{
					if (dataCallbackRunning.get())
					{
						callbackOverlap.set(true);
					}
				}

				@Override
				public void onError(Throwable throwable)
				{
					if (dataCallbackRunning.get())
					{
						callbackOverlap.set(true);
					}
					errorCallbackDone.countDown();
				}
			});
			assertTrue(dataEntered.await(5, TimeUnit.SECONDS),
					"data callback should start on the executor");
			concurrentSource.fail(new IOException("concurrent"));
			releaseData.countDown();
			assertTrue(errorCallbackDone.await(5, TimeUnit.SECONDS),
					"queued error callback should complete");
			assertTrue(!callbackOverlap.get(),
					"callbacks for one ReadListener must be serialized");
		}
		finally
		{
			releaseData.countDown();
			concurrentExecutor.shutdown();
			assertTrue(concurrentExecutor.awaitTermination(5, TimeUnit.SECONDS),
					"callback executor should terminate");
		}


		/*
		 * If a callback queued behind an accepted dispatcher is rejected,
		 * retire every queued item and restore each item's coalescing state.
		 */
		RejectAfterFirstExecutor rejectingExecutor = new RejectAfterFirstExecutor();
		BodySource queuedSource = new BodySource(
				"r".getBytes(StandardCharsets.US_ASCII));
		AtomicReference<Throwable> dispatchRejection = new AtomicReference<>();
		CkartaServletInputStream queuedStream =
				new CkartaServletInputStream(queuedSource, rejectingExecutor, true,
						(phase, failure) ->
						{
							if ("ReadListener.callback-dispatch".equals(phase))
							{
								dispatchRejection.set(failure);
							}
						});
		queuedStream.setReadListener(new ReadListener()
		{
			@Override
			public void onDataAvailable()
			{
			}

			@Override
			public void onAllDataRead()
			{
			}

			@Override
			public void onError(Throwable throwable)
			{
			}
		});
		assertTrue(atomicFlag(queuedStream, "callbackScheduled"),
				"accepted data dispatcher should reserve its callback");
		scheduleAllDataReadForTest(queuedStream);
		queuedStream.notifyBodyError(new IOException("queued body failure"));
		assertTrue(atomicFlag(queuedStream, "allDataReadNotified"),
				"all-data callback should be reserved before rejection");
		assertTrue(atomicFlag(queuedStream, "errorNotified"),
				"error callback should be reserved before rejection");
		assertEquals(2, callbackQueueSize(queuedStream),
				"all-data and error callbacks should wait behind data dispatch");

		rejectingExecutor.rejectSubsequent();
		rejectingExecutor.runFirst();
		assertTrue(!atomicFlag(queuedStream, "callbackScheduled"),
				"data callback reservation must be retired");
		assertTrue(!atomicFlag(queuedStream, "allDataReadNotified"),
				"rejected all-data callback reservation must be restored");
		assertTrue(!atomicFlag(queuedStream, "errorNotified"),
				"rejected error callback reservation must be restored");
		assertEquals(0, callbackQueueSize(queuedStream),
				"all callbacks affected by rejection must leave the queue");
		assertTrue(!callbackQueueRunning(queuedStream),
				"callback queue must return to idle after rejection");
		assertTrue(dispatchRejection.get() == rejectingExecutor.rejection(),
				"the original Executor rejection must reach diagnostics");

		/* Competing close calls must invoke the source's close exactly once. */
		BodySource closeSource = new BodySource(new byte[0]);
		CkartaServletInputStream closeStream =
				new CkartaServletInputStream(closeSource, executor, false);
		CountDownLatch closeStart = new CountDownLatch(1);
		AtomicReference<Throwable> closeFailure = new AtomicReference<>();
		Runnable closeTask = () ->
		{
			try
			{
				if (!closeStart.await(5, TimeUnit.SECONDS))
				{
					throw new AssertionError("close test start timed out");
				}
				closeStream.close();
			}
			catch (Throwable failure)
			{
				closeFailure.compareAndSet(null, failure);
			}
		};
		Thread firstClose = new Thread(closeTask, "ckarta-stream-close-1");
		Thread secondClose = new Thread(closeTask, "ckarta-stream-close-2");
		firstClose.start();
		secondClose.start();
		closeStart.countDown();
		firstClose.join(5000);
		secondClose.join(5000);
		assertTrue(!firstClose.isAlive() && !secondClose.isAlive(),
				"concurrent close threads should terminate");
		assertTrue(closeFailure.get() == null, "concurrent close should not fail");
		assertEquals(1, closeSource.closeCalls.get(),
				"BodySource.close must be invoked exactly once");


		/*
		 * BodySource.close must cancel but retain storage until an in-flight
		 * source read has returned.
		 */
		CloseAwareBodySource drainingSource = new CloseAwareBodySource();
		CkartaServletInputStream drainingStream =
				new CkartaServletInputStream(drainingSource, executor, false,
						(phase, failure) -> bodySourceDiagnosticCount.incrementAndGet());
		AtomicReference<Throwable> readFailure = new AtomicReference<>();
		AtomicReference<Throwable> drainingCloseFailure = new AtomicReference<>();
		Thread blockingReader = new Thread(() ->
		{
			try
			{
				drainingStream.read(ByteBuffer.allocate(1));
			}
			catch (Throwable failure)
			{
				readFailure.set(failure);
			}
		}, "ckarta-body-source-reader");
		blockingReader.start();
		assertTrue(drainingSource.readEntered.await(5, TimeUnit.SECONDS),
				"body source read should enter before close");
		Thread drainingCloser = new Thread(() ->
		{
			try
			{
				drainingStream.close();
			}
			catch (Throwable failure)
			{
				drainingCloseFailure.set(failure);
			}
		}, "ckarta-body-source-closer");
		drainingCloser.start();
		assertTrue(drainingSource.cancelObserved.await(5, TimeUnit.SECONDS),
				"close should request cancellation of the active read");
		assertTrue(!drainingSource.released.get(),
				"source storage must remain live while read is active");
		drainingSource.allowReadExit.countDown();
		blockingReader.join(5000);
		drainingCloser.join(5000);
		assertTrue(!blockingReader.isAlive() && !drainingCloser.isAlive(),
				"reader and closer should terminate");
		assertTrue(readFailure.get() instanceof IOException,
				"cancelled source read should report IOException");
		assertTrue(drainingCloseFailure.get() == null,
				"source close should finish after read retirement");
		assertTrue(drainingSource.released.get(),
				"source storage may be released after read retirement");
		assertEquals(1, drainingSource.closeCalls.get(),
				"source close must remain exactly once");
		assertEquals(3, bodySourceDiagnosticCount.get(),
				"deliberate BodySource failures must each be reported once");

		System.out.println("CKARTA_SERVLET_ASYNC_API_OK");
	}

	public static final class AsyncListenerImpl implements AsyncListener
	{
		@Override
		public void onComplete(jakarta.servlet.AsyncEvent event)
		{
		}

		@Override
		public void onTimeout(jakarta.servlet.AsyncEvent event)
		{
		}

		@Override
		public void onError(jakarta.servlet.AsyncEvent event)
		{
		}

		@Override
		public void onStartAsync(jakarta.servlet.AsyncEvent event)
		{
		}
	}
}
