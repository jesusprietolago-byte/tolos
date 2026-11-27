# Protocol

## RPC contract (planned, Supabase PostgREST)

```
POST /rest/v1/rpc/sync   { p_world, p_since_seq }
  -> { now, cursor, pet, events[], messages[], snapshot? }

POST /rest/v1/rpc/act    { p_world, p_action_id, p_type, p_payload }
  -> { ok: true, seq, pet, patch } | { ok: false, code }
```

`act` is `SECURITY DEFINER`: membership check → lock pet/world row `FOR UPDATE`
→ validate → apply → inventory update → append event → increment `last_seq` →
return. `p_action_id` unique index makes replays idempotent.

## Local fake server (today)

`LocalServer` exposes the same shape in-process, persisted to
`<save>/<profile>.sav` (key=value). See `shared/net/server.h`.

## Action types

feed, sleep, wash, play, cuddle, eat, inspect, move_to, use_object,
buy_furniture, place_furniture, send_message.

## Offline queue

- LittleFS JSONL, max 200 actions.
- `{uuid, type, payload, client_ts}`.
- Replay in batches of 20; server idempotent by uuid.
- Invalid actions return codes; client rolls back the optimistic prediction and
  shows a toast.
- Only mascot current activity is last-write-wins; both events are logged.

## Time

Server-only. Sync returns `now`; client keeps an offset. NTP for display only.
Decay is lazy from `stats_updated_at`; cap 24 h; multiply by 0.25 when no device
seen for 2 h; floor at 15; pet never dies.
