// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

struct MANTLEPLACERUNTIME_API FMantlePlaceRealtimeBinding
{
	FString Table;

	FString Filter;

	static const TCHAR* Schema();

	static const TCHAR* AnyEvent();

	static const TCHAR* ExportsTable();

	static const TCHAR* OrdersTable();

	static FMantlePlaceRealtimeBinding Exports(const FString& ConnectionId);

	static FMantlePlaceRealtimeBinding Order(const FString& OrderId);
};

enum class EMantlePlaceRealtimeMessageKind : uint8
{
	Reply,
	RowChange,
	ChannelError,
	Close,
	Ignored,
	Unreadable
};

struct MANTLEPLACERUNTIME_API FMantlePlaceRealtimeRowChange
{
	FString Table;

	FString Type;

	FString RecordJson;

	FString OldRecordJson;

	bool IsExport() const;

	bool IsOrder() const;
};

struct MANTLEPLACERUNTIME_API FMantlePlaceRealtimeMessage
{
	EMantlePlaceRealtimeMessageKind Kind = EMantlePlaceRealtimeMessageKind::Unreadable;

	FString Topic;

	FString Event;

	TOptional<FString> Ref;

	TOptional<FString> JoinRef;

	bool bOk = false;

	FString Reason;

	TOptional<FMantlePlaceRealtimeRowChange> Change;

	FString PayloadJson = TEXT("{}");
};

struct MANTLEPLACERUNTIME_API FMantlePlaceRealtimeLogic
{
	static const TCHAR* ProtocolVersion();

	static const TCHAR* SocketTopic();

	static FString Topic(const FString& UserId);

	static FString WireTopic(const FString& UserId);

	static FString SocketUrl(const FString& Location, const FString& PublishableKey);

	static FString WhyOff(const FString& Location, const FString& PublishableKey);

	static FString UserIdOf(const FString& AccessToken);

	static bool IsRefusal(const FString& Reason);

	static float BackoffSeconds(int32 Attempt);

	static FString RefText(int64 Counter);

	static FString Join(
		const FString& WireTopic,
		const FString& JoinRef,
		const FString& AccessToken,
		const FString& PresenceKey,
		const TArray<FMantlePlaceRealtimeBinding>& Bindings);

	static FString Track(const FString& WireTopic, const FString& JoinRef, const FString& Ref, const FString& PresenceJson);

	static FString Untrack(const FString& WireTopic, const FString& JoinRef, const FString& Ref);

	static FString Leave(const FString& WireTopic, const FString& JoinRef, const FString& Ref);

	static FString AccessToken(const FString& WireTopic, const FString& JoinRef, const FString& Ref, const FString& AccessToken);

	static FString Heartbeat(const FString& Ref);

	static FMantlePlaceRealtimeMessage Decode(const FString& Frame);

	static bool ParsePublished(const FString& Body, FString& OutLocation, FString& OutPublishableKey, FString& OutWhyNot);
};
