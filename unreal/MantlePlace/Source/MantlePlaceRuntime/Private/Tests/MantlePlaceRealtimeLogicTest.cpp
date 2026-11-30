// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Misc/Base64.h"
#include "MantlePlaceRealtimeLogic.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
using RtTL = FMantlePlaceRealtimeLogic;
using ERtTKind = EMantlePlaceRealtimeMessageKind;

const TCHAR* const RtTWireTopicText = TEXT("realtime:vault:user-1");
const TCHAR* const RtTConnection = TEXT("unreal-0123456789abcdef");

TSharedPtr<FJsonObject> RtTParseFrame(const FString& Frame)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Frame);
	FJsonSerializer::Deserialize(Reader, Root);
	return Root;
}

FString Str(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
{
	FString Value;
	if (Object.IsValid())
	{
		Object->TryGetStringField(Name, Value);
	}
	return Value;
}

TSharedPtr<FJsonObject> Obj(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
{
	const TSharedPtr<FJsonObject>* Found = nullptr;
	if (Object.IsValid() && Object->TryGetObjectField(Name, Found) && Found)
	{
		return *Found;
	}
	return nullptr;
}

FString Base64Url(const FString& Text)
{
	FTCHARToUTF8 Utf8(*Text);
	TArray<uint8> Bytes(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	FString Encoded = FBase64::Encode(Bytes);
	Encoded.ReplaceInline(TEXT("+"), TEXT("-"));
	Encoded.ReplaceInline(TEXT("/"), TEXT("_"));
	Encoded.ReplaceInline(TEXT("="), TEXT(""));
	return Encoded;
}

FString Jwt(const FString& Claims)
{
	return Base64Url(TEXT(R"j({"alg":"HS256","typ":"JWT"})j")) + TEXT(".") + Base64Url(Claims) + TEXT(".sig");
}

FString FrameOf(const FString& Event, const FString& Ref, const FString& Payload, const FString& JoinRef = FString())
{
	FString Frame = FString::Printf(TEXT(R"j({"topic":"%s","event":"%s","ref":%s,)j"), RtTWireTopicText, *Event, *Ref);
	if (!JoinRef.IsEmpty())
	{
		Frame += FString::Printf(TEXT(R"j("join_ref":"%s",)j"), *JoinRef);
	}
	return Frame + FString::Printf(TEXT(R"j("payload":%s})j"), *Payload);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceRealtimeBuildTest,
	"MantlePlace.Realtime.Build",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceRealtimeBuildTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("the contract topic"), RtTL::Topic(TEXT("user-1")), FString(TEXT("vault:user-1")));
	TestEqual(TEXT("the wire topic"), RtTL::WireTopic(TEXT("user-1")), FString(RtTWireTopicText));

	{
		const TSharedPtr<FJsonObject> Root = RtTParseFrame(
			RtTL::Join(RtTWireTopicText, TEXT("1"), TEXT("token-1"), RtTConnection, {FMantlePlaceRealtimeBinding::Exports(RtTConnection)}));
		TestTrue(TEXT("a join frame is JSON"), Root.IsValid());
		TestEqual(TEXT("join topic"), Str(Root, TEXT("topic")), FString(RtTWireTopicText));
		TestEqual(TEXT("join event"), Str(Root, TEXT("event")), FString(TEXT("phx_join")));
		TestEqual(TEXT("join ref"), Str(Root, TEXT("ref")), FString(TEXT("1")));
		TestEqual(TEXT("join_ref is the join's own ref"), Str(Root, TEXT("join_ref")), FString(TEXT("1")));

		const TSharedPtr<FJsonObject> Payload = Obj(Root, TEXT("payload"));
		TestEqual(TEXT("authorised with the session token"), Str(Payload, TEXT("access_token")), FString(TEXT("token-1")));
		const TSharedPtr<FJsonObject> Config = Obj(Payload, TEXT("config"));
		bool bPrivate = false;
		TestTrue(TEXT("config.private is present"), Config.IsValid() && Config->TryGetBoolField(TEXT("private"), bPrivate));
		TestTrue(TEXT("private: true"), bPrivate);
		TestEqual(TEXT("presence key"), Str(Obj(Config, TEXT("presence")), TEXT("key")), FString(RtTConnection));
		bool bSelf = true;
		Obj(Config, TEXT("broadcast"))->TryGetBoolField(TEXT("self"), bSelf);
		TestFalse(TEXT("no broadcast to self"), bSelf);

		const TArray<TSharedPtr<FJsonValue>>* Changes = nullptr;
		TestTrue(TEXT("postgres_changes is an array"), Config->TryGetArrayField(TEXT("postgres_changes"), Changes));
		if (Changes)
		{
			TestEqual(TEXT("one binding"), Changes->Num(), 1);
			const TSharedPtr<FJsonObject> Change = (*Changes)[0]->AsObject();
			TestEqual(TEXT("every change"), Str(Change, TEXT("event")), FString(TEXT("*")));
			TestEqual(TEXT("public schema"), Str(Change, TEXT("schema")), FString(TEXT("public")));
			TestEqual(TEXT("the exports table"), Str(Change, TEXT("table")), FString(TEXT("bundle_exports")));
			TestEqual(
				TEXT("filtered to this connection"),
				Str(Change, TEXT("filter")),
				FString(TEXT("target_connection_id=eq.")) + RtTConnection);
		}
	}

	{
		const TSharedPtr<FJsonObject> Root = RtTParseFrame(RtTL::Join(
			RtTWireTopicText,
			TEXT("4"),
			TEXT("t"),
			RtTConnection,
			{FMantlePlaceRealtimeBinding::Exports(RtTConnection), FMantlePlaceRealtimeBinding::Order(TEXT("ord-9"))}));
		const TArray<TSharedPtr<FJsonValue>>* Changes = nullptr;
		TestTrue(
			TEXT("a join that watches an order has bindings"),
			Obj(Obj(Root, TEXT("payload")), TEXT("config"))->TryGetArrayField(TEXT("postgres_changes"), Changes));
		if (Changes)
		{
			TestEqual(TEXT("two bindings"), Changes->Num(), 2);
			const TSharedPtr<FJsonObject> Order = (*Changes)[1]->AsObject();
			TestEqual(TEXT("the orders table"), Str(Order, TEXT("table")), FString(TEXT("orders")));
			TestEqual(TEXT("that one order"), Str(Order, TEXT("filter")), FString(TEXT("id=eq.ord-9")));
		}
	}

	{
		const FString Presence = TEXT(R"j({"protocol":1,"host":"unreal","document":"Site","reads":{"min":"1.0.0","maxMajor":3}})j");
		const TSharedPtr<FJsonObject> Root = RtTParseFrame(RtTL::Track(RtTWireTopicText, TEXT("1"), TEXT("2"), Presence));
		TestEqual(TEXT("track event"), Str(Root, TEXT("event")), FString(TEXT("presence")));
		TestEqual(TEXT("track ref"), Str(Root, TEXT("ref")), FString(TEXT("2")));
		TestEqual(TEXT("track join_ref"), Str(Root, TEXT("join_ref")), FString(TEXT("1")));
		const TSharedPtr<FJsonObject> Payload = Obj(Root, TEXT("payload"));
		TestEqual(TEXT("track type"), Str(Payload, TEXT("type")), FString(TEXT("presence")));
		TestEqual(TEXT("track event name"), Str(Payload, TEXT("event")), FString(TEXT("track")));
		const TSharedPtr<FJsonObject> Entry = Obj(Payload, TEXT("payload"));
		TestEqual(TEXT("the presence payload rides verbatim: host"), Str(Entry, TEXT("host")), FString(TEXT("unreal")));
		TestEqual(TEXT("... document"), Str(Entry, TEXT("document")), FString(TEXT("Site")));
		TestEqual(TEXT("... reads.min"), Str(Obj(Entry, TEXT("reads")), TEXT("min")), FString(TEXT("1.0.0")));
	}

	{
		const TSharedPtr<FJsonObject> Root = RtTParseFrame(RtTL::Untrack(RtTWireTopicText, TEXT("1"), TEXT("7")));
		const TSharedPtr<FJsonObject> Payload = Obj(Root, TEXT("payload"));
		TestEqual(TEXT("untrack event"), Str(Root, TEXT("event")), FString(TEXT("presence")));
		TestEqual(TEXT("untrack type"), Str(Payload, TEXT("type")), FString(TEXT("presence")));
		TestEqual(TEXT("untrack name"), Str(Payload, TEXT("event")), FString(TEXT("untrack")));
		TestFalse(TEXT("an untrack names no payload"), Payload->HasField(TEXT("payload")));
	}

	{
		const TSharedPtr<FJsonObject> Leave = RtTParseFrame(RtTL::Leave(RtTWireTopicText, TEXT("1"), TEXT("8")));
		TestEqual(TEXT("leave event"), Str(Leave, TEXT("event")), FString(TEXT("phx_leave")));
		TestEqual(TEXT("leave join_ref"), Str(Leave, TEXT("join_ref")), FString(TEXT("1")));

		const TSharedPtr<FJsonObject> Beat = RtTParseFrame(RtTL::Heartbeat(TEXT("9")));
		TestEqual(TEXT("the heartbeat rides the socket topic"), Str(Beat, TEXT("topic")), FString(TEXT("phoenix")));
		TestEqual(TEXT("heartbeat event"), Str(Beat, TEXT("event")), FString(TEXT("heartbeat")));
		TestTrue(TEXT("an empty payload"), Obj(Beat, TEXT("payload")).IsValid());
		TestFalse(TEXT("a heartbeat has no join_ref"), Beat->HasField(TEXT("join_ref")));

		const TSharedPtr<FJsonObject> Token = RtTParseFrame(RtTL::AccessToken(RtTWireTopicText, TEXT("1"), TEXT("10"), TEXT("token-2")));
		TestEqual(TEXT("access_token event"), Str(Token, TEXT("event")), FString(TEXT("access_token")));
		TestEqual(TEXT("on the channel"), Str(Token, TEXT("topic")), FString(RtTWireTopicText));
		TestEqual(TEXT("the new token"), Str(Obj(Token, TEXT("payload")), TEXT("access_token")), FString(TEXT("token-2")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceRealtimeDecodeTest,
	"MantlePlace.Realtime.Decode",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceRealtimeDecodeTest::RunTest(const FString& Parameters)
{
	{
		const FMantlePlaceRealtimeMessage Ok = RtTL::Decode(FrameOf(
			TEXT("phx_reply"),
			TEXT("\"1\""),
			TEXT(R"j({"status":"ok","response":{"postgres_changes":[{"id":31,"event":"*","schema":"public","table":"bundle_exports"}]}})j"),
			TEXT("1")));
		TestTrue(TEXT("a join reply is a reply"), Ok.Kind == ERtTKind::Reply);
		TestTrue(TEXT("ok"), Ok.bOk);
		TestEqual(TEXT("ref"), Ok.Ref.Get(TEXT("")), FString(TEXT("1")));
		TestEqual(TEXT("join_ref"), Ok.JoinRef.Get(TEXT("")), FString(TEXT("1")));
		TestEqual(TEXT("topic"), Ok.Topic, FString(RtTWireTopicText));
	}

	{
		const FMantlePlaceRealtimeMessage Presence = RtTL::Decode(
			FrameOf(TEXT("phx_reply"), TEXT("\"2\""), TEXT(R"j({"status":"ok","response":{}})j"), TEXT("1")));
		TestTrue(TEXT("a presence reply is a reply"), Presence.Kind == ERtTKind::Reply && Presence.bOk);
		TestEqual(TEXT("the answer to a track, by its ref"), Presence.Ref.Get(TEXT("")), FString(TEXT("2")));
	}

	{
		const FMantlePlaceRealtimeMessage Refused = RtTL::Decode(FrameOf(
			TEXT("phx_reply"),
			TEXT("\"1\""),
			TEXT(R"j({"status":"error","response":{"reason":"Unauthorized: You do not have permissions to read from this Channel topic: vault:user-1"}})j"),
			TEXT("1")));
		TestTrue(TEXT("a refused join is a reply"), Refused.Kind == ERtTKind::Reply);
		TestFalse(TEXT("not ok"), Refused.bOk);
		TestTrue(TEXT("with its reason"), Refused.Reason.Contains(TEXT("Unauthorized")));
		TestTrue(TEXT("a refusal: never retried"), RtTL::IsRefusal(Refused.Reason));
	}

	{
		const FMantlePlaceRealtimeMessage Transient = RtTL::Decode(FrameOf(
			TEXT("phx_reply"),
			TEXT("\"1\""),
			TEXT(R"j({"status":"error","response":{"reason":"MissingPartition: Realtime was unable to find the expected messages partition"}})j"),
			TEXT("1")));
		TestFalse(TEXT("a transient reply is not ok"), Transient.bOk);
		TestFalse(TEXT("and is not a refusal"), RtTL::IsRefusal(Transient.Reason));

		const FMantlePlaceRealtimeMessage Error = RtTL::Decode(FrameOf(TEXT("phx_error"), TEXT("null"), TEXT("{}"), TEXT("1")));
		TestTrue(TEXT("phx_error is a channel error"), Error.Kind == ERtTKind::ChannelError);
		TestFalse(TEXT("and transient"), RtTL::IsRefusal(Error.Reason));
		TestFalse(TEXT("a null ref is no ref"), Error.Ref.IsSet());

		const FMantlePlaceRealtimeMessage System = RtTL::Decode(FrameOf(
			TEXT("system"),
			TEXT("null"),
			TEXT(R"j({"channel":"vault:user-1","extension":"postgres_changes","message":"MissingPartition: Realtime was unable to find the expected messages partition","status":"error"})j")));
		TestTrue(TEXT("a system error is a channel error"), System.Kind == ERtTKind::ChannelError);
		TestTrue(TEXT("with its message"), System.Reason.Contains(TEXT("MissingPartition")));
	}

	{
		const FMantlePlaceRealtimeMessage System = RtTL::Decode(
			FrameOf(TEXT("system"), TEXT("null"), TEXT(R"j({"message":"Unauthorized: private channel","status":"error"})j")));
		TestTrue(TEXT("an Unauthorized system error is a channel error"), System.Kind == ERtTKind::ChannelError);
		TestTrue(TEXT("and a refusal"), RtTL::IsRefusal(System.Reason));
	}

	{
		const FMantlePlaceRealtimeMessage Ok = RtTL::Decode(FrameOf(
			TEXT("system"),
			TEXT("null"),
			TEXT(R"j({"extension":"postgres_changes","message":"Subscribed to PostgreSQL","status":"ok"})j")));
		TestTrue(TEXT("system ok is nothing to act on"), Ok.Kind == ERtTKind::Ignored);
		TestTrue(TEXT("presence_state is ignored"), RtTL::Decode(FrameOf(TEXT("presence_state"), TEXT("null"), TEXT("{}"))).Kind == ERtTKind::Ignored);
		TestTrue(
			TEXT("presence_diff is ignored"),
			RtTL::Decode(FrameOf(TEXT("presence_diff"), TEXT("null"), TEXT(R"j({"joins":{},"leaves":{}})j"))).Kind == ERtTKind::Ignored);
	}

	{
		const FMantlePlaceRealtimeMessage Close = RtTL::Decode(FrameOf(TEXT("phx_close"), TEXT("\"1\""), TEXT("{}"), TEXT("1")));
		TestTrue(TEXT("a channel close"), Close.Kind == ERtTKind::Close);
		TestEqual(TEXT("of that join"), Close.JoinRef.Get(TEXT("")), FString(TEXT("1")));
	}

	{
		const FMantlePlaceRealtimeMessage Export = RtTL::Decode(FrameOf(
			TEXT("postgres_changes"),
			TEXT("null"),
			TEXT(R"j({"ids":[31],"data":{"schema":"public","table":"bundle_exports","type":"INSERT","errors":null,"record":{"id":"exp-1","order_id":"ord-1","host":"unreal","target_connection_id":"unreal-0123456789abcdef","status":"sent","progress":null},"old_record":{}}})j")));
		TestTrue(TEXT("a row change"), Export.Kind == ERtTKind::RowChange && Export.Change.IsSet());
		if (Export.Change.IsSet())
		{
			const FMantlePlaceRealtimeRowChange& Change = Export.Change.GetValue();
			TestEqual(TEXT("table"), Change.Table, FString(TEXT("bundle_exports")));
			TestEqual(TEXT("type"), Change.Type, FString(TEXT("INSERT")));
			TestTrue(TEXT("an export change"), Change.IsExport());
			TestFalse(TEXT("not an order change"), Change.IsOrder());
			const TSharedPtr<FJsonObject> Record = RtTParseFrame(Change.RecordJson);
			TestEqual(TEXT("the record is the export row"), Str(Record, TEXT("id")), FString(TEXT("exp-1")));
			TestEqual(TEXT("with its status"), Str(Record, TEXT("status")), FString(TEXT("sent")));
		}
	}

	{
		const FMantlePlaceRealtimeMessage Order = RtTL::Decode(FrameOf(
			TEXT("postgres_changes"),
			TEXT("null"),
			TEXT(R"j({"ids":[32],"data":{"schema":"public","table":"orders","type":"UPDATE","record":{"id":"ord-1","status":"paid","processing_phase":"ready"},"old_record":{"id":"ord-1"}}})j")));
		TestTrue(TEXT("an order row change"), Order.Kind == ERtTKind::RowChange && Order.Change.IsSet());
		if (Order.Change.IsSet())
		{
			const FMantlePlaceRealtimeRowChange& Change = Order.Change.GetValue();
			TestEqual(TEXT("order type"), Change.Type, FString(TEXT("UPDATE")));
			TestTrue(TEXT("an order change"), Change.IsOrder());
			TestEqual(TEXT("its processing phase"), Str(RtTParseFrame(Change.RecordJson), TEXT("processing_phase")), FString(TEXT("ready")));
			TestEqual(TEXT("the old record kept"), Str(RtTParseFrame(Change.OldRecordJson), TEXT("id")), FString(TEXT("ord-1")));
		}
	}

	{
		const FMantlePlaceRealtimeMessage Beat = RtTL::Decode(TEXT(R"j({"topic":"phoenix","event":"phx_reply","ref":"9","payload":{"status":"ok","response":{}}})j"));
		TestTrue(TEXT("a heartbeat reply is a reply"), Beat.Kind == ERtTKind::Reply && Beat.bOk);
		TestEqual(TEXT("on the socket topic"), Beat.Topic, FString(TEXT("phoenix")));
		TestEqual(TEXT("with its ref"), Beat.Ref.Get(TEXT("")), FString(TEXT("9")));
		TestFalse(TEXT("and no join_ref"), Beat.JoinRef.IsSet());
	}

	{
		const FMantlePlaceRealtimeMessage Numeric =
			RtTL::Decode(TEXT(R"j({"topic":"phoenix","event":"phx_reply","ref":12,"payload":{"status":"ok"}})j"));
		TestEqual(TEXT("a numeric ref reads as text"), Numeric.Ref.Get(TEXT("")), FString(TEXT("12")));
		TestTrue(TEXT("not JSON is unreadable"), RtTL::Decode(TEXT("not json")).Kind == ERtTKind::Unreadable);
		TestTrue(TEXT("not an object is unreadable"), RtTL::Decode(TEXT("[1,2]")).Kind == ERtTKind::Unreadable);
		TestTrue(
			TEXT("a change with no record is unreadable"),
			RtTL::Decode(TEXT(R"j({"topic":"realtime:vault:user-1","event":"postgres_changes","payload":{"data":{"table":"orders"}}})j")).Kind
				== ERtTKind::Unreadable);
		TestTrue(TEXT("a frame with no event is unreadable"), RtTL::Decode(TEXT(R"j({"topic":"x","payload":{}})j")).Kind == ERtTKind::Unreadable);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceRealtimeChannelTest,
	"MantlePlace.Realtime.Channel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceRealtimeChannelTest::RunTest(const FString& Parameters)
{
	TestEqual(
		TEXT("a location websocket, the key and the protocol version"),
		RtTL::SocketUrl(TEXT("wss://realtime.test.example/realtime/v1"), TEXT("pk-1")),
		FString(TEXT("wss://realtime.test.example/realtime/v1/websocket?apikey=pk-1&vsn=1.0.0")));
	TestEqual(
		TEXT("https becomes wss, a trailing slash is dropped, the key is encoded"),
		RtTL::SocketUrl(TEXT("https://realtime.test.example/realtime/v1/"), TEXT("pk 1")),
		FString(TEXT("wss://realtime.test.example/realtime/v1/websocket?apikey=pk%201&vsn=1.0.0")));
	TestEqual(
		TEXT("a location already naming the websocket is not doubled"),
		RtTL::SocketUrl(TEXT("ws://127.0.0.1:5000/realtime/v1/websocket"), TEXT("k")),
		FString(TEXT("ws://127.0.0.1:5000/realtime/v1/websocket?apikey=k&vsn=1.0.0")));
	TestTrue(TEXT("no location, no URL"), RtTL::SocketUrl(TEXT(""), TEXT("k")).IsEmpty());
	TestTrue(TEXT("no key, no URL"), RtTL::SocketUrl(TEXT("wss://x"), TEXT(" ")).IsEmpty());
	TestTrue(TEXT("not a socket location"), RtTL::SocketUrl(TEXT("ftp://x"), TEXT("k")).IsEmpty());

	TestTrue(TEXT("both set: on"), RtTL::WhyOff(TEXT("wss://x"), TEXT("k")).IsEmpty());
	TestTrue(TEXT("names the location key"), RtTL::WhyOff(TEXT(""), TEXT("")).Contains(TEXT("realtimeUrl")));
	TestTrue(TEXT("and the publishable key"), RtTL::WhyOff(TEXT(""), TEXT("")).Contains(TEXT("realtimePublishableKey")));
	TestTrue(TEXT("the key alone"), RtTL::WhyOff(TEXT("wss://x"), TEXT("")).Contains(TEXT("realtimePublishableKey")));
	TestTrue(TEXT("the location alone"), RtTL::WhyOff(TEXT(""), TEXT("k")).Contains(TEXT("realtimeUrl")));
	TestTrue(TEXT("a location that is not a socket"), RtTL::WhyOff(TEXT("ftp://x"), TEXT("k")).Contains(TEXT("realtimeUrl")));

	TestEqual(TEXT("the user id is the token subject"), RtTL::UserIdOf(Jwt(TEXT(R"j({"sub":"user-1","role":"authenticated"})j"))), FString(TEXT("user-1")));
	TestTrue(TEXT("no subject"), RtTL::UserIdOf(Jwt(TEXT(R"j({"role":"anon"})j"))).IsEmpty());
	TestTrue(TEXT("not a JWT"), RtTL::UserIdOf(TEXT("opaque")).IsEmpty());
	TestTrue(TEXT("not base64url"), RtTL::UserIdOf(TEXT("a.@@@.c")).IsEmpty());
	TestTrue(TEXT("empty"), RtTL::UserIdOf(FString()).IsEmpty());

	TestEqual(TEXT("backoff first"), RtTL::BackoffSeconds(1), 1.0f);
	TestEqual(TEXT("backoff second"), RtTL::BackoffSeconds(2), 2.0f);
	TestEqual(TEXT("backoff third"), RtTL::BackoffSeconds(3), 5.0f);
	TestEqual(TEXT("backoff fourth"), RtTL::BackoffSeconds(4), 10.0f);
	TestEqual(TEXT("backoff held"), RtTL::BackoffSeconds(40), 10.0f);
	TestEqual(TEXT("backoff never below the first"), RtTL::BackoffSeconds(0), 1.0f);
	TestEqual(TEXT("a counter reads as text"), RtTL::RefText(42), FString(TEXT("42")));

	FString Location;
	FString Key;
	FString WhyNot;
	TestTrue(
		TEXT("the published answer reads"),
		RtTL::ParsePublished(TEXT(R"j({"url":" wss://realtime.test.example/realtime/v1 ","publishableKey":" pk-1 "})j"), Location, Key, WhyNot));
	TestEqual(TEXT("its location, trimmed"), Location, FString(TEXT("wss://realtime.test.example/realtime/v1")));
	TestEqual(TEXT("its key, trimmed"), Key, FString(TEXT("pk-1")));
	TestFalse(TEXT("an empty answer is refused"), RtTL::ParsePublished(TEXT(""), Location, Key, WhyNot));
	TestTrue(TEXT("and says so"), WhyNot.Contains(TEXT("empty")));
	TestFalse(TEXT("not JSON is refused"), RtTL::ParsePublished(TEXT("{nope"), Location, Key, WhyNot));
	TestFalse(TEXT("one field missing is refused"), RtTL::ParsePublished(TEXT(R"j({"url":"wss://x"})j"), Location, Key, WhyNot));
	TestFalse(
		TEXT("a url that is no socket is refused"),
		RtTL::ParsePublished(TEXT(R"j({"url":"ftp://x","publishableKey":"k"})j"), Location, Key, WhyNot));

	return true;
}

#endif
