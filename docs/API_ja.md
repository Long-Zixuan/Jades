# 翡翠 拡張 API

[简体中文](API.md) | [English](API_en.md) | [繁體中文（台灣）](API_zh_TW.md) | [繁體中文（香港）](API_zh_HK.md) | **日本語** | [README](../README_ja.md)

ほかの LeviLamina クライアント MOD は、`jades.dll` がエクスポートする C 関数を通じて、翡翠のブロック/エンティティ用ヒントカードの**アイコンを差し替え**、**カード下部にテキスト行を追加**し、プロバイダーを `Numpad0 → プラグイン設定` に表示できます。

インターフェースの設計は [Jade-Bedrock の拡張 API](https://github.com/ch1-k-mc/Jade-Bedrock/blob/main/docs/API.md) に着想を得ています。これは翡翠独自のインターフェースであり、Jade-Bedrock のエクスポートシンボルやデータ構造とは互換性がありません。

## 機能の概要

- `jades.lib` へのリンクは不要です。ヘッダーが読み込み済みの `jades.dll` を動的に解決します。
- 翡翠がインストールされていない場合、`available()` は false を返し、呼び出し側は安全に処理をスキップできます。
- プロバイダーはテキスト追加だけ、アイコン差し替えだけ、または両方を実行できます。
- ブロック/エンティティ ID で対象をフィルターできます。
- プロバイダーは `priority` 順に並び、値が小さいほど前に表示されます。
- プロバイダーは「プラグイン設定」に「サードパーティ: <表示名>」として自動的に表示され、実行中に切り替えられます。
- テキストは UTF-8 です。複数行のテキスト（`\n`）は個別の行に分割され、追加された行は常に組み込みの情報行より下に表示されます。

## 導入

`include` ディレクトリをプロジェクトのヘッダー検索パスに追加してください：

```lua
add_includedirs("<path to jades>/include")
```

`add_links("jades")` は不要です。MOD ローダーが読み込み依存関係をサポートしている場合は、`manifest.json` に次を追加できます：

```json
{
    "dependencies": [{ "name": "jades" }]
}
```

その後、MOD の `enable()` でプロバイダーを登録し、`disable()` で登録解除します。

## 例

```cpp
#include "jades/JadesApi.h"

#include <vector>

static std::vector<uint64_t> gProviders;

static void goldAppend(jades_context* ctx, void*) {
    auto& api = jadesapi::Api::get();

    // 1) コンテキストから現在のブロック/エンティティ ID を読み取る。
    //    ポインターはこのコールバック中だけ有効なので、保存するならコピーする。
    char const* rawId = api.typeId(ctx);
    if (rawId == nullptr) return;
    std::string id = rawId;

    // 2) 同じプロバイダーが複数のブロックに一致した場合、ID で区別する。
    if (api.target(ctx) != JADES_TARGET_BLOCK) return;
    if (id == "minecraft:gold_block") {
        api.addLine(ctx, "金ブロック");
    } else if (id == "minecraft:raw_gold_block") {
        api.addLine(ctx, "粗い金ブロック");
    } else {
        return;
    }

    int x = 0, y = 0, z = 0;
    api.position(ctx, x, y, z);
    api.addLine(ctx, "座標 " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z));
}

static void goldIcon(jades_context* ctx, void*) {
    jadesapi::Api::get().setIconItem(ctx, "minecraft:gold_ingot");
}

bool MyMod::enable() {
    auto& api = jadesapi::Api::get();
    if (!api.available()) return true;

    jades_provider_desc desc{};
    desc.uid                = "my_mod:gold_block";
    desc.display_name       = "My Mod: 金ブロック";
    desc.target             = JADES_TARGET_BLOCK;
    desc.targets            = "minecraft:gold_block,minecraft:raw_gold_block";
    desc.priority           = 0;
    desc.enabled_by_default = 1;
    desc.append             = goldAppend;
    desc.icon               = goldIcon;

    gProviders.push_back(api.registerProvider(desc));
    return true;
}

bool MyMod::disable() {
    auto& api = jadesapi::Api::get();
    for (auto id : gProviders) api.unregisterProvider(id);
    gProviders.clear();
    return true;
}
```

## `jades_provider_desc`

`jadesapi::Api::registerProvider(desc)` で登録します。ラッパーは `struct_size` を自動で設定し、成功すると非ゼロの `uint64_t` ID を返し、失敗すると `0` を返します。

| フィールド | 型 | 説明 |
| --- | --- | --- |
| `struct_size` | `uint32_t` | ラッパーが設定し、DLL が検証する構造体サイズ。C 関数を直接呼ぶ場合は `sizeof(jades_provider_desc)` に設定してください。 |
| `uid` | `char const*` | 必須、`namespace:path` 形式。プロバイダーの一意な ID。`minecraft`、`jades`、`jade`、`jade_access`、`debug` の名前空間は予約されています。同じ `uid` の重複登録はできません。 |
| `display_name` | `char const*` | 「プラグイン設定」に表示される名前。空にできます。空の場合は `uid` が使われます。 |
| `target` | `int` | `JADES_TARGET_BLOCK`（0）または `JADES_TARGET_ENTITY`（1）。 |
| `targets` | `char const*` | カンマ区切りの対象 ID リスト。例: `minecraft:gold_block,minecraft:iron_ore`。空または `nullptr` はその種類の全対象に一致します。 |
| `priority` | `int` | サードパーティプロバイダー間の表示順。値が小さいほど前に表示されます。既定値は `0`。 |
| `enabled_by_default` | `int` | 非 0 で初期状態が有効、0 で無効。 |
| `config_icon` | `char const*` | 設定画面用のアイコンアイテム ID として予約されています。現在の設定一覧ではアイコンを表示しません。 |
| `append` | コールバック | メインスレッドで呼ばれます。`addLine` でテキスト行を追加します。 |
| `icon` | コールバック | メインスレッドで呼ばれます。`setIconItem` でヒントカードのアイコンを差し替えます。 |
| `user` | `void*` | コールバックへそのまま渡されます。複数のプロバイダーを区別するのに使えます。 |

`append` と `icon` の少なくとも一方が必要で、両方とも未設定なら登録は失敗します。複数のアイコンプロバイダーが一致した場合は `priority` 順に呼ばれ、**最初にアイコンの設定に成功したプロバイダーが有効になります**。後続の `icon` コールバックは呼ばれませんが、`append` は実行されます。

## コンテキスト関数

すべての呼び出しは `jadesapi::Api::get()` を通じて行います。`jades_context*` は現在のコールバック中だけ有効です。

| ラッパーメソッド | エクスポートされた C 関数 | 説明 |
| --- | --- | --- |
| `available()` | `jades_api_version` | 翡翠が存在し、API バージョンが互換か確認します。 |
| `registerProvider(desc)` | `jades_register_provider` | プロバイダーを登録し ID を返します。失敗時は 0。 |
| `unregisterProvider(id)` | `jades_unregister_provider` | プロバイダーを登録解除します。実行中のコールバックが終わるのを待ってから戻ります。 |
| `target(ctx)` | `jades_ctx_target` | 現在の対象が `JADES_TARGET_BLOCK` か `JADES_TARGET_ENTITY` を返します。 |
| `typeId(ctx)` | `jades_ctx_type_id` | 現在のブロック/エンティティ ID。例: `minecraft:furnace`。 |
| `position(ctx, x, y, z)` | `jades_ctx_position` | ブロック座標。エンティティの場合は、そのエンティティがいるブロックの座標。 |
| `addLine(ctx, text)` | `jades_ctx_add_line` | ヒントカードの下部に UTF-8 のテキスト行を 1 行追加します。 |
| `setIconItem(ctx, itemId)` | `jades_ctx_set_icon_item` | カードのアイコンを指定アイテムのアイコンに差し替えます。無効なアイテム ID は無視されます。 |

## 動作と制限

- API が対応するのはブロックとエンティティのみです。流体向けのプロバイダーはありません。
- サードパーティが追加した行は、常に翡翠の組み込み情報行の後に表示されます。`priority` が決めるのはサードパーティ間の順序だけです。
- 1 行は最大 256 バイト、1 枚のヒントカードには最大 64 行の追加行が保持されます。超過分は破棄されます。
- テキストには `§` の書式コードを含められます（例: `§e金ブロック`）。HUD のフォントレンダラーが解釈します。
- プロバイダーの登録状態はメモリ内だけに保持されます。設定画面のトグルは現在のプロセス内で有効で、再起動後は `enabled_by_default` に戻ります。
- `jades_context` と、そこから返される文字列や座標はコールバック中だけ有効です。後で使うために生のポインターを保存しないでください。
- `append`/`icon` コールバックの中でプロバイダーを登録・登録解除しないでください。登録解除は実行中のコールバックが終わるのを待つため、デッドロックする可能性があります。
- 現在のバージョンにはサーバーデータ用コールバックや `data`/`serverConnected` のような異なる側のデータを取得するインターフェースはありません。プロバイダーはクライアントがアクセスできる対象情報だけを読めます。
- アイコンの差し替えはヒントカードのアイコンだけに影響し、ブロック/エンティティ名、名前空間、既定の対象解決は変更しません。
