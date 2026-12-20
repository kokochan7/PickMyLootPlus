// LabelResolver.h - locates each wanted ground item's visible text label in the
// game's UI tree (GameUiRoot) so pickup clicks land on the item's text box rather
// than on its 3D ground position. Used by the scan worker only (LootWorker.h).
#pragma once

#include "../../../../POEFixer/plugin_sdk/PluginSDK.h"

#include "LootTypes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace PickMyLoot {

namespace LabelMatch {

inline char LowerAscii(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

inline bool IsAsciiAlnum(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

inline std::string_view TrimAscii(std::string_view s) {
    while (!s.empty() && static_cast<unsigned char>(s.front()) <= 0x20) s.remove_prefix(1);
    while (!s.empty() && static_cast<unsigned char>(s.back()) <= 0x20) s.remove_suffix(1);
    return s;
}

inline bool EqualsIgnoreAsciiCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (LowerAscii(a[i]) != LowerAscii(b[i])) return false;
    }
    return true;
}

// Match quality of a UI element's text against an item's localized base name:
//   3 = exact match (after trimming)
//   2 = exact line match (e.g. identified rare/unique: "Doom Fang\nSapphire Ring")
//   1 = word-boundary substring match (e.g. "3x Exalted Orb", "Uncut Skill Gem (Level 19)",
//       "Sapphire Ring (Tier 3)", "Superior Iron Ring")
//   0 = no match
inline int MatchLabelText(std::string_view labelText, std::string_view baseName) {
    const std::string_view label = TrimAscii(labelText);
    const std::string_view base = TrimAscii(baseName);
    if (label.empty() || base.empty() || label.size() < base.size()) return 0;

    if (EqualsIgnoreAsciiCase(label, base)) return 3;

    // Check individual lines (identified items can place item name and base type on separate lines).
    size_t lineStart = 0;
    while (lineStart <= label.size()) {
        const size_t nl = label.find_first_of("\r\n", lineStart);
        const std::string_view line =
            TrimAscii(nl == std::string_view::npos ? label.substr(lineStart) : label.substr(lineStart, nl - lineStart));
        if (EqualsIgnoreAsciiCase(line, base)) return 2;
        if (nl == std::string_view::npos) break;
        lineStart = nl + 1;
    }

    // Word-boundary substring search (ASCII case-insensitive, preserves UTF-8 multibyte sequences).
    for (size_t i = 0; i + base.size() <= label.size(); ++i) {
        if (i > 0 && IsAsciiAlnum(label[i - 1])) continue;
        const size_t end = i + base.size();
        if (end < label.size() && IsAsciiAlnum(label[end])) continue;
        if (EqualsIgnoreAsciiCase(label.substr(i, base.size()), base)) return 1;
    }
    return 0;
}

// Known non-ground-label HUD/panel control names under GameUiRoot to skip during discovery BFS.
inline bool IsNonLabelControlName(std::string_view name) {
    if (name.empty()) return false;
    std::string lower;
    lower.reserve(name.size());
    for (char c : name) lower.push_back(LowerAscii(c));

    static constexpr const char* kSkip[] = {
        "chat",        "quest",    "minimap",   "overlay_map", "world_map", "skill",
        "flask",       "buff",     "party",     "tooltip",     "menu",      "atlas",
        "passive",     "inventory","stash",     "vendor",      "shop",      "trade",
        "guild",       "social",   "challenge", "mtx",         "microtransaction",
        "character",   "settings", "options",   "death_screen","exp_bar",   "mana",
        "life",
    };
    for (const char* pat : kSkip) {
        if (lower.find(pat) != std::string::npos) return true;
    }
    return false;
}

}  // namespace LabelMatch

class LabelResolver {
public:
    void ClearCache() { m_labelRoot = 0; }

    // Resolves visible UI text labels for all `wanted` items in `items` (which are
    // already sorted nearest-to-player first). Sets labelUiAddr, labelX/Y/W/H, hasLabel.
    void Resolve(const PluginSDK::Context* ctx, std::vector<GroundItem>& items, float dispW, float dispH) {
        if (!ctx || dispW < 16.f || dispH < 16.f) return;

        // Collect deduplicated localized base names of wanted items.
        std::vector<std::string_view> wantedBases;
        wantedBases.reserve(items.size());
        std::unordered_set<std::string_view> seenBases;
        for (const GroundItem& g : items) {
            if (!g.wanted || g.baseName.empty()) continue;
            if (seenBases.insert(g.baseName).second) wantedBases.push_back(g.baseName);
        }
        if (wantedBases.empty()) return;

        const uintptr_t gameRoot = ctx->Ui.GetGameUiRoot();
        if (gameRoot == 0) return;

        std::vector<Candidate> candidates;
        bool scannedFull = false;

        // Stage 1: fast path through the cached ground-labels container under GameUiRoot.
        if (m_labelRoot != 0 && ctx->Ui.IsVisible(m_labelRoot)) {
            CollectCandidates(ctx, m_labelRoot, m_labelRoot, wantedBases, kCachedMaxDepth, kCachedMaxNodes, false,
                              candidates);
        }

        // Stage 2: if the cached container yielded nothing (first pass, area change, or UI rebuild),
        // do a bounded BFS from GameUiRoot to discover the ground-labels container and labels.
        if (candidates.empty()) {
            m_labelRoot = 0;
            scannedFull = true;
            CollectCandidates(ctx, gameRoot, 0, wantedBases, kFullMaxDepth, kFullMaxNodes, true, candidates);
        }
        if (candidates.empty()) return;

        // Stage 3: resolve clickable screen rects in a single batch ABI hop.
        ResolveRects(ctx, candidates, dispW, dispH);

        // Stage 4: assign the best matching on-screen text label to each wanted item.
        const float maxDist = std::max(400.f, dispH * 0.45f);
        std::vector<bool> used(candidates.size(), false);
        std::unordered_set<uintptr_t> usedClickAddrs;
        std::unordered_map<uintptr_t, int> rootVotes;
        int matchedCount = 0;

        for (GroundItem& g : items) {
            if (!g.wanted || g.baseName.empty()) continue;
            int bestIdx = -1;
            int bestScore = 0;
            float bestDist = maxDist + 1.f;

            for (size_t i = 0; i < candidates.size(); ++i) {
                if (used[i] || !candidates[i].rectOk) continue;
                const Candidate& c = candidates[i];
                if (usedClickAddrs.count(c.clickAddr) != 0) continue;
                const int score = LabelMatch::MatchLabelText(c.text, g.baseName);
                if (score == 0) continue;

                const float cx = c.x + c.w * 0.5f;
                const float cy = c.y + c.h * 0.5f;
                float dist = 0.f;
                if (g.hasScreenPos) {
                    const float dx = cx - g.screenX;
                    const float dy = cy - g.screenY;
                    dist = std::sqrt(dx * dx + dy * dy);
                    if (dist > maxDist) continue;
                }

                if (score > bestScore || (score == bestScore && dist < bestDist)) {
                    bestScore = score;
                    bestDist = dist;
                    bestIdx = static_cast<int>(i);
                }
            }

            if (bestIdx >= 0) {
                used[static_cast<size_t>(bestIdx)] = true;
                const Candidate& c = candidates[static_cast<size_t>(bestIdx)];
                usedClickAddrs.insert(c.clickAddr);
                g.labelUiAddr = c.clickAddr;
                g.labelX = c.x;
                g.labelY = c.y;
                g.labelW = c.w;
                g.labelH = c.h;
                g.hasLabel = true;
                ++matchedCount;
                if (c.topChild != 0) ++rootVotes[c.topChild];
            }
        }

        // Remember the winning top-level child of GameUiRoot so subsequent passes only scan it.
        if (scannedFull && matchedCount > 0 && !rootVotes.empty()) {
            uintptr_t bestRoot = 0;
            int bestVotes = 0;
            for (const auto& [root, votes] : rootVotes) {
                if (votes > bestVotes) {
                    bestVotes = votes;
                    bestRoot = root;
                }
            }
            m_labelRoot = bestRoot;
        } else if (!scannedFull && matchedCount == 0) {
            // Cached root had candidates that did not match any wanted item's screen position:
            // drop the cache so the next pass rediscovers it.
            m_labelRoot = 0;
        }
    }

private:
    static constexpr int kFullMaxDepth = 10;
    static constexpr int kFullMaxNodes = 3500;
    static constexpr int kCachedMaxDepth = 8;
    static constexpr int kCachedMaxNodes = 2000;
    static constexpr size_t kMaxLabelTextBytes = 256;

    struct Candidate {
        uintptr_t   addr = 0;
        uintptr_t   clickAddr = 0;
        uintptr_t   topChild = 0;
        std::string text;
        float       x = 0.f, y = 0.f, w = 0.f, h = 0.f;
        bool        rectOk = false;
    };

    static bool IsValidLabelRect(float x, float y, float w, float h, float dispW, float dispH) {
        if (w < 8.f || h < 8.f) return false;
        if (w > dispW * 0.65f || h > dispH * 0.25f) return false;
        const float cx = x + w * 0.5f;
        const float cy = y + h * 0.5f;
        return cx >= 2.f && cy >= 2.f && cx < dispW - 2.f && cy < dispH - 2.f;
    }

    static bool MatchesAnyWanted(std::string_view text, const std::vector<std::string_view>& wantedBases) {
        for (std::string_view base : wantedBases) {
            if (LabelMatch::MatchLabelText(text, base) > 0) return true;
        }
        return false;
    }

    static void CollectCandidates(const PluginSDK::Context* ctx, uintptr_t startRoot, uintptr_t fixedTopChild,
                                  const std::vector<std::string_view>& wantedBases, int maxDepth, int maxNodes,
                                  bool filterTopLevelPanels, std::vector<Candidate>& out) {
        struct Node {
            uintptr_t addr;
            uintptr_t topChild;
            int       depth;
        };
        std::deque<Node> q;
        q.push_back({startRoot, fixedTopChild, 0});
        const bool hasCtrlNames = filterTopLevelPanels && ctx->Ui.HasControlNames();
        int visited = 0;

        while (!q.empty() && visited < maxNodes) {
            const Node cur = q.front();
            q.pop_front();
            if (cur.addr == 0) continue;
            if (!ctx->Ui.IsVisible(cur.addr)) continue;
            ++visited;

            if (hasCtrlNames && cur.depth == 1) {
                const std::string ctrl = ctx->Ui.GetControlName(cur.addr);
                if (LabelMatch::IsNonLabelControlName(ctrl)) continue;
            }

            if (cur.depth > 0 || fixedTopChild != 0) {
                std::string text = ctx->Ui.GetText(cur.addr);
                if (text.empty()) text = ctx->Ui.GetStringId(cur.addr);
                if (!text.empty() && text.size() <= kMaxLabelTextBytes && MatchesAnyWanted(text, wantedBases)) {
                    Candidate c;
                    c.addr = cur.addr;
                    c.clickAddr = cur.addr;
                    c.topChild = cur.topChild;
                    c.text = std::move(text);
                    out.push_back(std::move(c));
                    continue;
                }
            }

            if (cur.depth >= maxDepth) continue;
            const std::vector<uintptr_t> children = ctx->Ui.GetChildren(cur.addr);
            for (uintptr_t child : children) {
                if (child == 0) continue;
                const uintptr_t top = (cur.topChild != 0) ? cur.topChild : (cur.depth == 0 ? child : 0);
                q.push_back({child, top, cur.depth + 1});
            }
        }
    }

    static void ResolveRects(const PluginSDK::Context* ctx, std::vector<Candidate>& candidates, float dispW,
                             float dispH) {
        std::vector<uintptr_t> addrs;
        addrs.reserve(candidates.size());
        for (const Candidate& c : candidates) addrs.push_back(c.addr);

        const std::vector<PluginSDK::UiService::ScreenRect> rects = ctx->Ui.ComputeScreenRects(addrs);
        const bool haveBatch = rects.size() == candidates.size();

        for (size_t i = 0; i < candidates.size(); ++i) {
            Candidate& c = candidates[i];
            float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
            bool ok = false;
            if (haveBatch && rects[i].ok) {
                x = rects[i].x;
                y = rects[i].y;
                w = rects[i].w;
                h = rects[i].h;
                ok = true;
            } else {
                ok = ctx->Ui.ComputeScreenRect(c.addr, x, y, w, h);
            }

            if (ok && IsValidLabelRect(x, y, w, h, dispW, dispH)) {
                c.clickAddr = c.addr;
                c.x = x;
                c.y = y;
                c.w = w;
                c.h = h;
                c.rectOk = true;
                continue;
            }

            // If a text leaf has a 0-sized rect, walk up to its immediate clickable label box.
            uintptr_t cur = c.addr;
            for (int up = 0; up < 2; ++up) {
                const PluginSDK::UiElement elem = ctx->Ui.Read(cur);
                if (!elem.Valid || elem.ParentAddress == 0) break;
                cur = elem.ParentAddress;
                float px = 0.f, py = 0.f, pw = 0.f, ph = 0.f;
                if (ctx->Ui.ComputeScreenRect(cur, px, py, pw, ph) && IsValidLabelRect(px, py, pw, ph, dispW, dispH)) {
                    c.clickAddr = cur;
                    c.x = px;
                    c.y = py;
                    c.w = pw;
                    c.h = ph;
                    c.rectOk = true;
                    break;
                }
            }
        }
    }

    uintptr_t m_labelRoot = 0;
};

}  // namespace PickMyLoot
