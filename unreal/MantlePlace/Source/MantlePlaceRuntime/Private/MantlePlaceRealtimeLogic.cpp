// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceRealtimeLogic.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/Base64.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	using FCondensedWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

	FString Serialize(const TSharedRef<FJsonObject>& Object)
	{
		FString Out;
		const TSharedRef<FCondensedWriter> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Object, Writer);
		return Out;
	}

	bool ParseObject(const FString& Text, TSharedPtr<FJsonObject>& OutObject)
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, OutObject) && OutObject.IsValid();
	}

	FString StringField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
	{
		FString Value;
		if (Object.IsValid())
		{
			Object->TryGetStringField(Name, Value);
		}
		return Value;
	}

	TSharedPtr<FJsonObject> ObjectField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		if (Object.IsValid() && Object->TryGetObjectField(Name, Found) && Found && Found->IsValid())
		{
			return *Found;
		}
		return nullptr;
	}

	FString Frame(
		const FString& Topic,
		const FString& Name,
		const FString& Ref,
		const TOptional<FString>& JoinRef,
		const TSharedRef<FJsonObject>& Payload)
	{
		const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
		Root->SetStringField(TEXT("topic"), Topic);
		Root->SetStringField(TEXT("event"), Name);
		Root->SetObjectField(TEXT("payload"), Payload);
		Root->SetStringField(TEXT("ref"), Ref);
		if (JoinRef.IsSet())
		{
			Root->SetStringField(TEXT("join_ref"), JoinRef.GetValue());
		}
		return Serialize(Root);
	}

	TOptional<FString> RefOf(const TSharedPtr<FJsonObject>& Root, const TCHAR* Field)
	{
		const TSharedPtr<FJsonValue>* Found = Root->Values.Find(Field);
		if (!Found || !Found->IsValid())
		{
			return TOptional<FString>();
		}
		const EJson Type = (*Found)->Type;
		if (Type == EJson::String || Type == EJson::Number)
		{
			return TOptional<FString>((*Found)->AsString());
		}
		return TOptional<FString>();
	}

	FMantlePlaceRealtimeMessage UnreadableMessage(const FString& Topic, const FString& Name)
	{
		FMantlePlaceRealtimeMessage Message;
		Message.Kind = EMantlePlaceRealtimeMessageKind::Unreadable;
		Message.Topic = Topic;
		Message.Event = Name;
		return Message;
	}

	FString ReasonOf(const TSharedPtr<FJsonObject>& Payload)
	{
		const FString Fallback = TEXT("The platform refused the request.");
		const TSharedPtr<FJsonValue>* Response = Payload.IsValid() ? Payload->Values.Find(TEXT("response")) : nullptr;
		if (!Response || !Response->IsValid())
		{
			return Fallback;
		}
		if ((*Response)->Type == EJson::String)
		{
			const FString Bare = (*Response)->AsString();
			if (!Bare.IsEmpty())
			{
				return Bare;
			}
		}
		const TSharedPtr<FJsonObject> ResponseObject = ObjectField(Payload, TEXT("response"));
		FString Reason = StringField(ResponseObject, TEXT("reason"));
		if (Reason.IsEmpty())
		{
			Reason = StringField(ResponseObject, TEXT("message"));
		}
		return Reason.IsEmpty() ? Fallback : Reason;
	}

	bool StartsWithNoCase(const FString& Text, const TCHAR* Prefix)
	{
		return Text.StartsWith(Prefix, ESearchCase::IgnoreCase);
	}
}

const TCHAR* FMantlePlaceRealtimeBinding::Schema()
{
	return TEXT("public");
}

const TCHAR* FMantlePlaceRealtimeBinding::AnyEvent()
{
	return TEXT("*");
}

const TCHAR* FMantlePlaceRealtimeBinding::ExportsTable()
{
	return TEXT("bundle_exports");
}

const TCHAR* FMantlePlaceRealtimeBinding::OrdersTable()
{
	return TEXT("orders");
}

FMantlePlaceRealtimeBinding FMantlePlaceRealtimeBinding::Exports(const FString& ConnectionId)
{
	return FMantlePlaceRealtimeBinding{ExportsTable(), TEXT("target_connection_id=eq.") + ConnectionId};
}

FMantlePlaceRealtimeBinding FMantlePlaceRealtimeBinding::Order(const FString& OrderId)
{
	return FMantlePlaceRealtimeBinding{OrdersTable(), TEXT("id=eq.") + OrderId};
}

bool FMantlePlaceRealtimeRowChange::IsExport() const
{
	return Table.Equals(FMantlePlaceRealtimeBinding::ExportsTable(), ESearchCase::CaseSensitive);
}

bool FMantlePlaceRealtimeRowChange::IsOrder() const
{
	return Table.Equals(FMantlePlaceRealtimeBinding::OrdersTable(), ESearchCase::CaseSensitive);
}

const TCHAR* FMantlePlaceRealtimeLogic::ProtocolVersion()
{
	return TEXT("1.0.0");
}

const TCHAR* FMantlePlaceRealtimeLogic::SocketTopic()
{
	return TEXT("phoenix");
}

FString FMantlePlaceRealtimeLogic::Topic(const FString& UserId)
{
	return TEXT("vault:") + UserId;
}

FString FMantlePlaceRealtimeLogic::WireTopic(const FString& UserId)
{
	return TEXT("realtime:") + Topic(UserId);
}

FString FMantlePlaceRealtimeLogic::SocketUrl(const FString& Location, const FString& PublishableKey)
{
	const FString Key = PublishableKey.TrimStartAndEnd();
	FString At = Location.TrimStartAndEnd();
	while (At.EndsWith(TEXT("/")))
	{
		At.LeftChopInline(1, EAllowShrinking::No);
	}
	if (Key.IsEmpty() || At.IsEmpty())
	{
		return FString();
	}

	if (StartsWithNoCase(At, TEXT("https://")))
	{
		At = TEXT("wss://") + At.RightChop(8);
	}
	else if (StartsWithNoCase(At, TEXT("http://")))
	{
		At = TEXT("ws://") + At.RightChop(7);
	}

	const bool bSecure = StartsWithNoCase(At, TEXT("wss://"));
	if (!bSecure && !StartsWithNoCase(At, TEXT("ws://")))
	{
		return FString();
	}
	const FString Rest = At.RightChop(bSecure ? 6 : 5);
	if (Rest.IsEmpty() || Rest.Contains(TEXT(" ")) || Rest.StartsWith(TEXT("/")))
	{
		return FString();
	}

	if (!At.EndsWith(TEXT("/websocket"), ESearchCase::IgnoreCase))
	{
		At += TEXT("/websocket");
	}

	return At + (At.Contains(TEXT("?")) ? TEXT("&") : TEXT("?")) + TEXT("apikey=") + FGenericPlatformHttp::UrlEncode(Key)
	     + TEXT("&vsn=") + ProtocolVersion();
}

FString FMantlePlaceRealtimeLogic::WhyOff(const FString& Location, const FString& PublishableKey)
{
	const bool bNoLocation = SocketUrl(Location, TEXT("k")).IsEmpty();
	const bool bNoKey = PublishableKey.TrimStartAndEnd().IsEmpty();
	if (!bNoLocation && !bNoKey)
	{
		return FString();
	}

	const TCHAR* Missing = bNoLocation && bNoKey
		? TEXT("no Realtime location (realtimeUrl) and no publishable key (realtimePublishableKey) are configured")
		: bNoLocation ? TEXT("no usable Realtime location (realtimeUrl) is configured")
		              : TEXT("no Realtime publishable key (realtimePublishableKey) is configured");
	return FString::Printf(
		TEXT("Connected host is off: %s, so this Unreal joins no channel and tracks no presence. Send to it is unavailable; Download still works."),
		Missing);
}

FString FMantlePlaceRealtimeLogic::UserIdOf(const FString& AccessToken)
{
	TArray<FString> Parts;
	AccessToken.ParseIntoArray(Parts, TEXT("."), false);
	if (Parts.Num() != 3 || Parts[1].IsEmpty())
	{
		return FString();
	}

	FString Encoded = Parts[1].Replace(TEXT("-"), TEXT("+")).Replace(TEXT("_"), TEXT("/"));
	while (Encoded.Len() % 4 != 0)
	{
		Encoded.AppendChar(TEXT('='));
	}

	TArray<uint8> Bytes;
	if (!FBase64::Decode(Encoded, Bytes))
	{
		return FString();
	}
	Bytes.Add(0);
	const FString Json = FString(FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Bytes.GetData())).Get());

	TSharedPtr<FJsonObject> Claims;
	return ParseObject(Json, Claims) ? StringField(Claims, TEXT("sub")) : FString();
}

bool FMantlePlaceRealtimeLogic::IsRefusal(const FString& Reason)
{
	return Reason.Contains(TEXT("Unauthorized"), ESearchCase::IgnoreCase);
}

float FMantlePlaceRealtimeLogic::BackoffSeconds(int32 Attempt)
{
	static const float Steps[] = {1.0f, 2.0f, 5.0f, 10.0f};
	return Steps[FMath::Clamp(Attempt, 1, 4) - 1];
}

FString FMantlePlaceRealtimeLogic::RefText(int64 Counter)
{
	return FString::Printf(TEXT("%lld"), Counter);
}

FString FMantlePlaceRealtimeLogic::Join(
	const FString& WireTopic,
	const FString& JoinRef,
	const FString& AccessToken,
	const FString& PresenceKey,
	const TArray<FMantlePlaceRealtimeBinding>& Bindings)
{
	const TSharedRef<FJsonObject> Broadcast = MakeShared<FJsonObject>();
	Broadcast->SetBoolField(TEXT("ack"), false);
	Broadcast->SetBoolField(TEXT("self"), false);

	const TSharedRef<FJsonObject> Presence = MakeShared<FJsonObject>();
	Presence->SetStringField(TEXT("key"), PresenceKey);
	Presence->SetBoolField(TEXT("enabled"), true);

	TArray<TSharedPtr<FJsonValue>> Changes;
	for (const FMantlePlaceRealtimeBinding& Binding : Bindings)
	{
		const TSharedRef<FJsonObject> Change = MakeShared<FJsonObject>();
		Change->SetStringField(TEXT("event"), FMantlePlaceRealtimeBinding::AnyEvent());
		Change->SetStringField(TEXT("schema"), FMantlePlaceRealtimeBinding::Schema());
		Change->SetStringField(TEXT("table"), Binding.Table);
		Change->SetStringField(TEXT("filter"), Binding.Filter);
		Changes.Add(MakeShared<FJsonValueObject>(Change));
	}

	const TSharedRef<FJsonObject> Config = MakeShared<FJsonObject>();
	Config->SetObjectField(TEXT("broadcast"), Broadcast);
	Config->SetObjectField(TEXT("presence"), Presence);
	Config->SetArrayField(TEXT("postgres_changes"), Changes);
	Config->SetBoolField(TEXT("private"), true);

	const TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetObjectField(TEXT("config"), Config);
	Payload->SetStringField(TEXT("access_token"), AccessToken);
	return Frame(WireTopic, TEXT("phx_join"), JoinRef, JoinRef, Payload);
}

FString FMantlePlaceRealtimeLogic::Track(
	const FString& WireTopic, const FString& JoinRef, const FString& Ref, const FString& PresenceJson)
{
	TSharedPtr<FJsonObject> Entry;
	if (!ParseObject(PresenceJson, Entry))
	{
		Entry = MakeShared<FJsonObject>();
	}
	const TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("type"), TEXT("presence"));
	Payload->SetStringField(TEXT("event"), TEXT("track"));
	Payload->SetObjectField(TEXT("payload"), Entry);
	return Frame(WireTopic, TEXT("presence"), Ref, JoinRef, Payload);
}

FString FMantlePlaceRealtimeLogic::Untrack(const FString& WireTopic, const FString& JoinRef, const FString& Ref)
{
	const TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("type"), TEXT("presence"));
	Payload->SetStringField(TEXT("event"), TEXT("untrack"));
	return Frame(WireTopic, TEXT("presence"), Ref, JoinRef, Payload);
}

FString FMantlePlaceRealtimeLogic::Leave(const FString& WireTopic, const FString& JoinRef, const FString& Ref)
{
	return Frame(WireTopic, TEXT("phx_leave"), Ref, JoinRef, MakeShared<FJsonObject>());
}

FString FMantlePlaceRealtimeLogic::AccessToken(
	const FString& WireTopic, const FString& JoinRef, const FString& Ref, const FString& AccessToken)
{
	const TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("access_token"), AccessToken);
	return Frame(WireTopic, TEXT("access_token"), Ref, JoinRef, Payload);
}

FString FMantlePlaceRealtimeLogic::Heartbeat(const FString& Ref)
{
	return Frame(SocketTopic(), TEXT("heartbeat"), Ref, TOptional<FString>(), MakeShared<FJsonObject>());
}

FMantlePlaceRealtimeMessage FMantlePlaceRealtimeLogic::Decode(const FString& Frame)
{
	TSharedPtr<FJsonObject> Root;
	if (!ParseObject(Frame, Root))
	{
		return UnreadableMessage(FString(), FString());
	}

	const FString Topic = StringField(Root, TEXT("topic"));
	const FString Name = StringField(Root, TEXT("event"));
	const TSharedPtr<FJsonObject> Payload = ObjectField(Root, TEXT("payload"));

	FMantlePlaceRealtimeMessage Message;
	Message.Topic = Topic;
	Message.Event = Name;
	Message.Ref = RefOf(Root, TEXT("ref"));
	Message.JoinRef = RefOf(Root, TEXT("join_ref"));
	Message.PayloadJson = Payload.IsValid() ? Serialize(Payload.ToSharedRef()) : FString(TEXT("{}"));

	if (Name == TEXT("phx_reply"))
	{
		Message.Kind = EMantlePlaceRealtimeMessageKind::Reply;
		Message.bOk = StringField(Payload, TEXT("status")) == TEXT("ok");
		Message.Reason = Message.bOk ? FString() : ReasonOf(Payload);
		return Message;
	}

	if (Name == TEXT("phx_error"))
	{
		Message.Kind = EMantlePlaceRealtimeMessageKind::ChannelError;
		Message.Reason = TEXT("The channel failed (phx_error).");
		return Message;
	}

	if (Name == TEXT("phx_close"))
	{
		Message.Kind = EMantlePlaceRealtimeMessageKind::Close;
		return Message;
	}

	if (Name == TEXT("system"))
	{
		if (StringField(Payload, TEXT("status")) == TEXT("error"))
		{
			const FString Text = StringField(Payload, TEXT("message"));
			Message.Kind = EMantlePlaceRealtimeMessageKind::ChannelError;
			Message.Reason = Text.IsEmpty() ? FString(TEXT("The channel failed.")) : Text;
		}
		else
		{
			Message.Kind = EMantlePlaceRealtimeMessageKind::Ignored;
		}
		return Message;
	}

	if (Name == TEXT("postgres_changes"))
	{
		const TSharedPtr<FJsonObject> Data = ObjectField(Payload, TEXT("data"));
		const TSharedPtr<FJsonObject> Record = ObjectField(Data, TEXT("record"));
		if (!Data.IsValid() || !Record.IsValid())
		{
			return UnreadableMessage(Topic, Name);
		}

		const TSharedPtr<FJsonObject> Old = ObjectField(Data, TEXT("old_record"));
		FMantlePlaceRealtimeRowChange Change;
		Change.Table = StringField(Data, TEXT("table"));
		Change.Type = StringField(Data, TEXT("type"));
		Change.RecordJson = Serialize(Record.ToSharedRef());
		Change.OldRecordJson = Old.IsValid() ? Serialize(Old.ToSharedRef()) : FString(TEXT("{}"));
		Message.Kind = EMantlePlaceRealtimeMessageKind::RowChange;
		Message.Change = Change;
		return Message;
	}

	Message.Kind = Name.IsEmpty() ? EMantlePlaceRealtimeMessageKind::Unreadable : EMantlePlaceRealtimeMessageKind::Ignored;
	return Message;
}

bool FMantlePlaceRealtimeLogic::ParsePublished(
	const FString& Body, FString& OutLocation, FString& OutPublishableKey, FString& OutWhyNot)
{
	OutLocation.Reset();
	OutPublishableKey.Reset();
	OutWhyNot.Reset();

	if (Body.TrimStartAndEnd().IsEmpty())
	{
		OutWhyNot = TEXT("the platform's answer was empty");
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	if (!ParseObject(Body, Root))
	{
		OutWhyNot = TEXT("the platform's answer was not JSON");
		return false;
	}

	const FString Url = StringField(Root, TEXT("url"));
	const FString Key = StringField(Root, TEXT("publishableKey"));
	if (Url.TrimStartAndEnd().IsEmpty() || Key.TrimStartAndEnd().IsEmpty())
	{
		OutWhyNot = TEXT("the platform's answer did not carry both a url and a publishableKey");
		return false;
	}

	if (SocketUrl(Url, Key).IsEmpty())
	{
		OutWhyNot = TEXT("the platform's answer carried a url that is not a socket location");
		return false;
	}

	OutLocation = Url.TrimStartAndEnd();
	OutPublishableKey = Key.TrimStartAndEnd();
	return true;
}
