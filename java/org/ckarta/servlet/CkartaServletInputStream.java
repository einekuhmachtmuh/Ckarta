package org.ckarta.servlet;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.Objects;
import java.util.concurrent.Executor;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.BiConsumer;
import java.util.function.Consumer;
import java.util.logging.Level;
import java.util.logging.Logger;

import jakarta.servlet.ReadListener;
import jakarta.servlet.ServletInputStream;

/**
 * Minimal Servlet 6.1 input-stream semantic adapter over a container-owned
 * request-body source.
 *
 * <p>The source is deliberately abstract: native queue ownership, connection
 * cancellation and readiness notification remain outside the application API
 * and are supplied by the container integration layer.</p>
 */
public final class CkartaServletInputStream extends ServletInputStream
{
	private static final Logger LOGGER =
			Logger.getLogger(CkartaServletInputStream.class.getName());

	interface BodySource extends AutoCloseable
	{
		int DATA = 0;
		int WOULD_BLOCK = 1;
		int EOF = 2;
		int ERROR = 3;

		/*
		 * All BodySource methods may race with close(). Implementations must
		 * synchronize their own storage lifetime: close atomically rejects new
		 * operations, signals cancellation to blocking reads, waits for every
		 * in-flight source method (including readiness/interest queries) to
		 * return, and only then releases backing storage. A stream-level closed
		 * check is not a substitute for this source-side check/use boundary.
		 */
		int read(ByteBuffer destination, boolean blocking) throws IOException;

		boolean isReady();

		boolean isFinished();

		/**
		 * Registers a level-triggered readiness callback. If the source is already
		 * ready when this method is called, the callback must be invoked or a
		 * subsequent isReady() observation must make the condition visible.
		 */
		void setReadInterest(Runnable onReady);

		/**
		 * Registers a callback carrying the source's terminal error. The callback
		 * must be invoked at most once for a given terminal source state.
		 */
		void setErrorInterest(Consumer<Throwable> onError);

		/*
		 * Must be safe concurrently with every source method. It rejects new
		 * operations, cancels blocking reads, waits for in-flight calls to
		 * leave, and only then releases storage.
		 */
		@Override
		void close() throws IOException;
	}

	private final BodySource source;
	private final Executor callbackExecutor;
	private final boolean asyncStarted;
	private final BiConsumer<String, Throwable> diagnosticReporter;
	private final AtomicBoolean closeStarted = new AtomicBoolean();
	private final AtomicBoolean callbackScheduled = new AtomicBoolean();
	private final AtomicBoolean allDataReadNotified = new AtomicBoolean();
	private final AtomicBoolean errorNotified = new AtomicBoolean();
	private final AtomicReference<ReadListener> listener = new AtomicReference<>();
	private final AtomicReference<IOException> terminalError = new AtomicReference<>();
	private record CallbackTask(Runnable callback, Runnable rejectionRetirement)
	{
	}

	private final Object listenerLock = new Object();
	private final Object callbackQueueLock = new Object();
	private final Deque<CallbackTask> callbackQueue = new ArrayDeque<>();
	private boolean callbackQueueRunning;
	private volatile boolean nonBlocking;
	private final ThreadLocal<Boolean> readyPermit = new ThreadLocal<>();
	private volatile boolean waitingForData;
	private volatile boolean closed;

	public CkartaServletInputStream(
			BodySource source,
			Executor callbackExecutor,
			boolean asyncStarted)
	{
		this(source, callbackExecutor, asyncStarted,
				(phase, failure) -> LOGGER.log(Level.SEVERE,
						"phase=" + phase + " request_identity=unbound", failure));
	}

	public CkartaServletInputStream(
			BodySource source,
			Executor callbackExecutor,
			boolean asyncStarted,
			BiConsumer<String, Throwable> diagnosticReporter)
	{
		this.source = Objects.requireNonNull(source, "source");
		this.callbackExecutor = Objects.requireNonNull(callbackExecutor, "callbackExecutor");
		this.asyncStarted = asyncStarted;
		this.diagnosticReporter = Objects.requireNonNull(
				diagnosticReporter, "diagnosticReporter");
	}

	@Override
	public boolean isFinished()
	{
		return closed || source.isFinished();
	}

	@Override
	public boolean isReady()
	{
		if (closed || terminalError.get() != null)
		{
			readyPermit.remove();
			return false;
		}
		if (!nonBlocking)
		{
			return true;
		}

		/*
		 * Publish the wait state before checking readiness. A level-triggered
		 * source callback racing either observation can then schedule a wakeup.
		 */
		waitingForData = true;
		boolean ready = source.isReady();
		if (!ready)
		{
			ready = source.isReady();
		}
		if (ready)
		{
			waitingForData = false;
			readyPermit.set(Boolean.TRUE);
		}
		else
		{
			readyPermit.remove();
		}
		return ready;
	}

	@Override
	public void setReadListener(ReadListener readListener)
	{
		Objects.requireNonNull(readListener, "readListener");
		if (!asyncStarted)
		{
			throw new IllegalStateException("ReadListener requires async processing");
		}
		if (closed || terminalError.get() != null)
		{
			throw new IllegalStateException("input stream is not active");
		}

		boolean finished;
		boolean ready;
		synchronized (listenerLock)
		{
			if (!this.listener.compareAndSet(null, readListener))
			{
				throw new IllegalStateException("ReadListener is already set");
			}
			nonBlocking = true;
		}
		finished = source.isFinished();
		ready = !finished && source.isReady();
		waitingForData = !finished && !ready;

		/*
		 * Register interests after releasing listenerLock. A source is allowed
		 * to notify synchronously when readiness/error is already observable.
		 */
		source.setErrorInterest(this::notifyBodyError);
		source.setReadInterest(() -> scheduleDataAvailable(false));

		if (finished || (!ready && source.isFinished()))
		{
			scheduleAllDataRead();
		}
		else if (ready || source.isReady())
		{
			scheduleDataAvailable(true);
		}
	}

	@Override
	public int read() throws IOException
	{
		byte[] one = new byte[1];
		int count = read(one, 0, 1);
		return count == -1 ? -1 : one[0] & 0xff;
	}

	@Override
	public int read(byte[] b, int off, int len) throws IOException
	{
		Objects.requireNonNull(b, "b");
		if (off < 0 || len < 0 || off > b.length - len)
		{
			throw new IndexOutOfBoundsException();
		}
		if (len == 0)
		{
			return 0;
		}
		return read(ByteBuffer.wrap(b, off, len));
	}

	@Override
	public int read(ByteBuffer buffer) throws IOException
	{
		Objects.requireNonNull(buffer, "buffer");
		if (closed)
		{
			readyPermit.remove();
			throw new IOException("input stream is closed");
		}
		IOException existingError = terminalError.get();
		if (existingError != null)
		{
			readyPermit.remove();
			throw existingError;
		}
		int initialPosition = buffer.position();
		if (!buffer.hasRemaining())
		{
			return 0;
		}
		checkReadPermission();

		ByteBuffer destination = buffer.duplicate();
		int result;
		try
		{
			result = source.read(destination, !nonBlocking);
		}
		catch (IOException error)
		{
			readyPermit.remove();
			notifyBodyError(error);
			throw error;
		}
		catch (RuntimeException error)
		{
			readyPermit.remove();
			notifyBodyError(error);
			throw error;
		}

		switch (result)
		{
			case BodySource.DATA ->
			{
				int bytesRead = destination.position() - initialPosition;
				if (bytesRead <= 0 || bytesRead > buffer.remaining())
				{
					readyPermit.remove();
					throw new IOException("body source returned invalid read length");
				}
				buffer.limit(initialPosition + bytesRead);
				readyPermit.remove();
				return bytesRead;
			}
			case BodySource.EOF ->
			{
				readyPermit.remove();
				waitingForData = false;
				scheduleAllDataRead();
				return -1;
			}
			case BodySource.WOULD_BLOCK ->
			{
				readyPermit.remove();
				waitingForData = true;
				if (nonBlocking)
				{
					/*
					 * Data may have arrived between the native WOULD_BLOCK
					 * result and publication of waitingForData. Recheck after
					 * publishing the wait state to avoid a lost callback.
					 */
					if (source.isReady())
					{
						waitingForData = false;
						scheduleDataAvailable(false);
					}
					throw new IllegalStateException(
							"read became non-ready during non-blocking read");
				}
				throw new IOException("blocking body source unexpectedly would block");
			}
			case BodySource.ERROR ->
			{
				readyPermit.remove();
				IOException error = terminalError.get();
				if (error == null)
				{
					notifyBodyError(null);
					error = terminalError.get();
				}
				throw error;
			}
			default ->
			{
				readyPermit.remove();
				throw new IOException("invalid body source result: " + result);
			}
		}
	}

	@Override
	public int readLine(byte[] b, int off, int len) throws IOException
	{
		checkBlockingOnly();
		return super.readLine(b, off, len);
	}

	@Override
	public byte[] readAllBytes() throws IOException
	{
		checkBlockingOnly();
		return super.readAllBytes();
	}

	@Override
	public int readNBytes(byte[] b, int off, int len) throws IOException
	{
		checkBlockingOnly();
		return super.readNBytes(b, off, len);
	}

	@Override
	public byte[] readNBytes(int len) throws IOException
	{
		checkBlockingOnly();
		return super.readNBytes(len);
	}

	void notifyBodyError(Throwable error)
	{
		notifyBodyError(error, "BodySource");
	}

	private void notifyBodyError(Throwable error, String phase)
	{
		IOException converted;
		if (error == null)
		{
			converted = new IOException("request body error");
		}
		else if (error instanceof IOException ioException)
		{
			converted = ioException;
		}
		else
		{
			converted = new IOException("request body error", error);
		}
		if (terminalError.compareAndSet(null, converted))
		{
			reportDiagnostic(phase, converted);
			scheduleError();
		}
	}

	private void reportDiagnostic(String phase, Throwable failure)
	{
		try
		{
			diagnosticReporter.accept(phase, failure);
		}
		catch (Throwable reporterFailure)
		{
			LOGGER.log(Level.SEVERE,
					"phase=diagnostic-reporter-failure reporter-phase=" + phase,
					reporterFailure);
			LOGGER.log(Level.SEVERE,
					"phase=original-failure-after-reporter-error reporter-phase=" + phase,
					failure);
		}
	}

	private void checkBlockingOnly()
	{
		if (nonBlocking)
		{
			throw new IllegalStateException("operation is illegal in non-blocking mode");
		}
	}

	private void checkReadPermission()
	{
		if (!nonBlocking || Boolean.TRUE.equals(readyPermit.get()))
		{
			return;
		}
		throw new IllegalStateException(
				"non-blocking read requires isReady() to return true");
	}

	private void enqueueCallback(Runnable callback, Runnable rejectionRetirement)
	{
		boolean startDrain;
		synchronized (callbackQueueLock)
		{
			callbackQueue.addLast(new CallbackTask(callback, rejectionRetirement));
			startDrain = !callbackQueueRunning;
			if (startDrain)
			{
				callbackQueueRunning = true;
			}
		}
		if (startDrain)
		{
			dispatchNextCallback(true);
		}
	}

	private void dispatchNextCallback(boolean propagateRejection)
	{
		CallbackTask task;
		synchronized (callbackQueueLock)
		{
			task = callbackQueue.pollFirst();
			if (task == null)
			{
				callbackQueueRunning = false;
				return;
			}
		}

		try
		{
			callbackExecutor.execute(() ->
			{
				try
				{
					task.callback().run();
				}
				finally
				{
					dispatchNextCallback(false);
				}
			});
		}
		catch (RuntimeException error)
		{
			Deque<CallbackTask> rejectedTasks = new ArrayDeque<>();
			rejectedTasks.addLast(task);
			synchronized (callbackQueueLock)
			{
				while (!callbackQueue.isEmpty())
				{
					rejectedTasks.addLast(callbackQueue.removeFirst());
				}
				callbackQueueRunning = false;
			}

			for (CallbackTask rejectedTask : rejectedTasks)
			{
				try
				{
					rejectedTask.rejectionRetirement().run();
				}
				catch (Throwable retirementFailure)
				{
					reportDiagnostic("ReadListener.callback-retirement", retirementFailure);
				}
			}
			reportDiagnostic("ReadListener.callback-dispatch", error);
			if (propagateRejection)
			{
				throw error;
			}
		}
	}

	private void scheduleDataAvailable(boolean initial)
	{
		if (closed || listener.get() == null || terminalError.get() != null)
		{
			return;
		}
		if (!initial && !waitingForData)
		{
			return;
		}
		if (!callbackScheduled.compareAndSet(false, true))
		{
			return;
		}
		try
		{
			enqueueCallback(this::invokeDataAvailable, () ->
			{
				callbackScheduled.set(false);
				waitingForData = true;
			});
		}
		catch (RuntimeException error)
		{
			callbackScheduled.set(false);
			throw error;
		}
	}

	private void invokeDataAvailable()
	{
		try
		{
			ReadListener current;
			synchronized (listenerLock)
			{
				current = listener.get();
			}
			if (closed || current == null || terminalError.get() != null)
			{
				return;
			}

			waitingForData = false;
			readyPermit.set(Boolean.TRUE);
			current.onDataAvailable();
		}
		catch (Throwable error)
		{
			notifyBodyError(error, "ReadListener.onDataAvailable");
		}
		finally
		{
			readyPermit.remove();
			callbackScheduled.set(false);
			if (terminalError.get() == null && source.isFinished())
			{
				scheduleAllDataRead();
			}
			else if (terminalError.get() == null && waitingForData && source.isReady())
			{
				scheduleDataAvailable(false);
			}
		}
	}

	private void scheduleAllDataRead()
	{
		ReadListener current = listener.get();
		if (closed || current == null || terminalError.get() != null
				|| !allDataReadNotified.compareAndSet(false, true))
		{
			return;
		}
		try
		{
			enqueueCallback(() ->
			{
				ReadListener currentListener;
				synchronized (listenerLock)
				{
					currentListener = listener.get();
				}
				if (closed || currentListener == null || terminalError.get() != null)
				{
					return;
				}
				try
				{
					currentListener.onAllDataRead();
				}
				catch (Throwable error)
				{
					notifyBodyError(error, "ReadListener.onAllDataRead");
				}
			}, () -> allDataReadNotified.set(false));
		}
		catch (RuntimeException error)
		{
			allDataReadNotified.set(false);
			throw error;
		}
	}

	private void scheduleError()
	{
		if (closed || listener.get() == null || terminalError.get() == null
				|| !errorNotified.compareAndSet(false, true))
		{
			return;
		}
		try
		{
			enqueueCallback(() ->
			{
				ReadListener currentListener;
				synchronized (listenerLock)
				{
					currentListener = listener.get();
				}
				IOException error = terminalError.get();
				if (closed || currentListener == null || error == null)
				{
					return;
				}
				try
				{
					currentListener.onError(error);
				}
				catch (Throwable callbackFailure)
				{
					/* Terminal error remains authoritative; retain callback diagnostics. */
					reportDiagnostic("ReadListener.onError", callbackFailure);
				}
			}, () -> errorNotified.set(false));
		}
		catch (RuntimeException submissionFailure)
		{
			errorNotified.set(false);
			throw submissionFailure;
		}
	}

	@Override
	public void close() throws IOException
	{
		if (closeStarted.compareAndSet(false, true))
		{
			closed = true;
			readyPermit.remove();
			waitingForData = false;
			source.close();
		}
	}
}
