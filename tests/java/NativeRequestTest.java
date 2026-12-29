package org.ckarta.connector;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;

public final class NativeRequestTest
{
	private NativeRequestTest()
	{
	}

	private static ByteBuffer metadata(
			String method, String target, String protocol, boolean closeRequired)
	{
		byte[] methodBytes = method.getBytes(StandardCharsets.US_ASCII);
		byte[] targetBytes = target.getBytes(StandardCharsets.US_ASCII);
		byte[] protocolBytes = protocol.getBytes(StandardCharsets.US_ASCII);
		ByteBuffer result = ByteBuffer.allocateDirect(
				13 + methodBytes.length + targetBytes.length + protocolBytes.length);
		result.order(ByteOrder.BIG_ENDIAN);
		result.putInt(methodBytes.length);
		result.putInt(targetBytes.length);
		result.putInt(protocolBytes.length);
		result.put(methodBytes);
		result.put(targetBytes);
		result.put(protocolBytes);
		result.put(closeRequired ? (byte) 1 : (byte) 0);
		result.flip();
		return result;
	}

	private static boolean contains(ByteBuffer source, String expected)
	{
		ByteBuffer view = source.asReadOnlyBuffer();
		byte[] actual = new byte[view.remaining()];
		view.get(actual);
		return expected.equals(new String(actual, StandardCharsets.US_ASCII));
	}

	private static void expectInvalid(ByteBuffer metadata)
	{
		boolean rejected = false;
		try
		{
			new NativeRequest(1L, metadata, ByteBuffer.allocateDirect(0));
		}
		catch (IllegalArgumentException expected)
		{
			rejected = true;
		}
		assert rejected : "malformed metadata must be rejected";
	}

	public static void main(String[] args)
	{
		ByteBuffer wire = metadata("GET", "/handoff-one", "HTTP/1.1", false);
		NativeRequest request = new NativeRequest(
				805498L, wire, ByteBuffer.allocateDirect(0));

		assert request.handle() == 805498L;
		assert contains(request.methodBytes(), "GET");
		assert contains(request.targetBytes(), "/handoff-one");
		assert contains(request.protocolBytes(), "HTTP/1.1");
		assert !request.connectionCloseRequired();
		assert wire.position() == 0 : "construction must not move caller position";
		assert request.metadata().isReadOnly();
		assert request.data().isDirect();

		NativeRequest closeRequest = new NativeRequest(
				2L,
				metadata("GET", "/close", "HTTP/1.1", true),
				ByteBuffer.allocateDirect(0));
		assert closeRequest.connectionCloseRequired();

		ByteBuffer malformed = ByteBuffer.allocateDirect(13)
				.order(ByteOrder.BIG_ENDIAN);
		malformed.putInt(-1);
		malformed.putInt(1);
		malformed.putInt(8);
		malformed.put((byte) 0);
		malformed.flip();
		expectInvalid(malformed);

		System.out.println("CKARTA_NATIVE_REQUEST_OK");
	}
}
