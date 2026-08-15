# Storage schema

Room is the local source of truth for indexed metadata and app-owned state. Media bytes remain in MediaStore/SAF/file providers. URI access and persisted grants are treated as revocable.

## Entity relationship diagram

```mermaid
erDiagram
  ARTIST ||--o{ ALBUM : owns
  ARTIST ||--o{ TRACK : performs
  ALBUM ||--o{ TRACK : contains
  TRACK ||--o| LYRICS : has
  TRACK ||--o{ PLAY_HISTORY : records
  PLAYLIST ||--o{ PLAYLIST_ITEM : contains
  TRACK ||--o{ PLAYLIST_ITEM : references
  AUDIOGRAM ||--o{ THRESHOLD_POINT : contains
  AUDIOGRAM ||--o{ COMPENSATION_PROFILE : derives
  PRESET ||--o{ BATCH_JOB : uses
  OUTPUT_DEVICE ||--o{ DEVICE_PROFILE : configures
```

## Core tables

| Table | Important columns / constraints |
|---|---|
| `artist` | `id PK`, normalized name, sort name; index normalized name |
| `album` | `id PK`, title, album_artist_id FK, year, artwork_uri; index title/artist |
| `track` | `id PK`, content_uri UNIQUE, document_id, title, artist_id, album_id, duration_ms, codec, rate, bits, channels, disc_no, track_no, favorite, source_revision, scan_seen_at |
| `genre`, `track_genre` | normalized many-to-many genres |
| `playlist` | `id PK`, name, created/modified timestamps |
| `playlist_item` | playlist_id, track_id, position; unique playlist/position |
| `play_history` | track_id, started_at, completed, played_ms |
| `lyrics` | track_id UNIQUE, source_uri, offset_ms, parsed_version, source_revision |
| `lyric_line` | lyrics_id, timestamp_ms, sequence, text; ordered compound index |
| `metadata_draft` | track_id UNIQUE, base_revision, JSON patch, modified_at |
| `preset` | id, unique user-visible name per scope, schema_version, config_json, built_in |
| `audiogram` | id, kind, calibration_json nullable, protocol_version, created_at |
| `threshold_point` | audiogram_id, ear, frequency_hz, level, confirmed, trials; unique audiogram/ear/frequency |
| `compensation_profile` | id, audiogram_id, target_curve_id, max_boost_db, preamp_db, filters_json, schema_version |
| `output_device` | stable_key, type, identity_json, last_capabilities_json, evidence_level, last_seen_at |
| `device_profile` | id, output stable_key nullable, category, display_name, settings_json |
| `batch_job` | id, input_uri, preset_id, output_format, output_uri, status, progress_permille, error_code, timestamps |
| `scan_root` | URI, persisted permission flags, enabled, last scan token |
| `app_setting` | typed key/value for non-sensitive local settings |

## Search

Use an FTS5 virtual table over track title, artist, album, composer, and genre. Triggers or repository transactions keep it synchronized. Search is debounced, cancellable, paged, and offline.

## Migration/versioning

- Room migrations are explicit and tested from every supported schema version.
- JSON blobs include `schemaVersion`; unknown fields are preserved when practical.
- Preset and DSP validation runs after deserialization.
- Destructive migration is never the production default.

## Safe metadata writes

1. Keep edits in `metadata_draft`.
2. On Save, verify URI permission and `source_revision`.
3. Write to a sibling temporary document/file where provider semantics permit.
4. Flush, parse, and validate the result.
5. Replace the original only after explicit confirmation and supported atomic/safe semantics; otherwise create a new file.
6. Update the Room index and remove the draft after success.

Provider limitations must be reported. The app must not pretend an immutable MediaStore/provider item was modified.

## Deletion and privacy

A “delete all app data” operation removes Room data, app-private files, caches, imported models, profiles, and persisted URI grants where possible. It does not delete user music unless the user selects a separate, explicit media deletion flow with platform confirmation.
