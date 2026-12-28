// Interface languages. The English text is the key; add a column here for another language.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>

namespace lang
{
enum Id { automatic, korean, english, japanese };
inline const std::map<juce::String, std::array<const char*, 2>>& table()
{
    static const std::map<juce::String, std::array<const char*, 2>> t {
        //  English                      Korean                         Japanese
        { "Record",                    { "녹음",                        "録音" } },
        { "Waiting",                   { "대기 중",                     "待機中" } },
        { "Recording",                 { "녹음 중",                     "録音中" } },
        { "Play",                      { "재생",                        "再生" } },
        { "Stop",                      { "정지",                        "停止" } },
        { "Chop mode",                 { "차핑 모드",                   "チョップ" } },
        { "Open...",                   { "열기…",                       "開く…" } },
        { "Drag chops out",            { "조각 끌어내기",               "チョップを書き出す" } },
        { "Undo cut",                  { "마지막 취소",                 "取り消す" } },
        { "Clear all",                 { "모두 지우기",                 "すべて消去" } },
        { "Auto chop",                 { "자동 분할",                   "自動分割" } },
        { "Equal parts",               { "균등 분할",                   "等分割" } },
        { "Few",                       { "적게",                        "少なめ" } },
        { "Normal",                    { "보통",                        "標準" } },
        { "Many",                      { "많이",                        "多め" } },
        { "parts",                     { "등분",                        "等分" } },
        { "More",                      { "더보기",                      "詳細" } },
        { "Back",                      { "돌아가기",                    "戻る" } },
        { "Buy me a coffee",           { "커피 한 잔 사주기",           "コーヒーをおごる" } },
        { "Pitch and tempo",           { "음정 · 템포",                 "ピッチ・テンポ" } },
        { "Pads and playing",          { "패드 · 연주",                 "パッド・演奏" } },
        { "Pitch",                     { "음정",                        "ピッチ" } },
        { "Fine",                      { "미세",                        "微調整" } },
        { "All",                       { "전체",                        "全体" } },
        { "This pad",                  { "이 패드",                     "このパッド" } },
        { "semitones",                 { "반음",                        "半音" } },
        { "st",                        { "반음",                        "半音" } },
        { "cents",                     { "센트",                        "セント" } },
        { "Match key",                 { "키 맞춤",                     "キーを合わせる" } },
        { "Sample",                    { "샘플",                        "サンプル" } },
        { "Song",                      { "곡",                          "曲" } },
        { "Listen",                    { "듣고 찾기",                   "聴いて検出" } },
        { "Listening...",              { "듣는 중…",                    "検出中…" } },
        { "Auto",                      { "자동",                        "自動" } },
        { "not found",                 { "못 찾음",                     "検出できず" } },
        { "Choose",                    { "고르세요",                    "選択" } },
        { "major",                     { "장조",                        "メジャー" } },
        { "minor",                     { "단조",                        "マイナー" } },
        { "Follow tempo",              { "팔로우 템포",                 "テンポに追従" } },
        { "Time flex",                 { "타임 플렉스",                 "タイムフレックス" } },
        { "Keep length",               { "음정 바꿔도 길이 유지",       "長さを保つ" } },
        { "Sample tempo",              { "샘플 템포",                   "サンプルのテンポ" } },
        { "detected",                  { "자동으로 찾음",               "自動検出" } },
        { "from Logic",                { "Logic에서 녹음",              "Logicから録音" } },
        { "typed in",                  { "직접 입력",                   "手入力" } },
        { "unknown",                   { "못 찾음",                     "不明" } },
        { "Original",                  { "원본",                        "原音" } },
        { "By hand",                   { "직접",                        "手動" } },
        { "untouched",                 { "원본 그대로",                 "原音のまま" } },
        { "shorter",                   { "짧게",                        "短く" } },
        { "longer",                    { "길게",                        "長く" } },
        { "same tempo",                { "템포가 같음",                 "同じテンポ" } },
        { "Type the sample's BPM first", { "샘플 BPM을 먼저 입력하세요", "先にサンプルのBPMを入力してください" } },
        { "The sample's own tempo. Click to type it; /2 and x2 if it was counted wrong", { "샘플의 원래 빠르기입니다. 눌러서 직접 입력하고, 두 배나 절반으로 잘못 찾았으면 /2, x2를 누르세요", "サンプル本来のテンポ。クリックで入力、倍や半分に誤検出されたら /2・x2" } },
        { "Original: the sample is not changed. Logic: fitted to the project tempo. By hand: any length", { "원본: 바꾸지 않습니다. Logic: 프로젝트 템포에 맞춥니다. 직접: 원하는 만큼 늘이거나 줄입니다", "原音: 変更なし。Logic: プロジェクトのテンポに合わせる。手動: 自由に伸縮" } },
        { "Now",                       { "지금",                        "現在" } },
        { "length",                    { "길이",                        "長さ" } },
        { "processing...",             { "처리 중…",                    "処理中…" } },
        { "Pad",                       { "패드",                        "パッド" } },
        { "Level",                     { "크기",                        "音量" } },
        { "Pan",                       { "좌우",                        "パン" } },
        { "Filter",                    { "필터",                        "フィルター" } },
        { "Fade in",                   { "페이드 인",                   "フェードイン" } },
        { "Fade out",                  { "페이드 아웃",                 "フェードアウト" } },
        { "Reverse",                   { "거꾸로",                      "リバース" } },
        { "One shot",                  { "원샷",                        "ワンショット" } },
        { "Cut each other",            { "서로 끊기",                   "互いに止める" } },
        { "Velocity",                  { "벨로시티",                    "ベロシティ" } },
        { "Snap to hits",              { "타격음에 붙이기",             "アタックに吸着" } },
        { "Note repeat",               { "노트 리피트",                 "ノートリピート" } },
        { "Swing",                     { "스윙",                        "スウィング" } },
        { "16 level tune",             { "16레벨 튠",                   "16レベル・チューン" } },
        { "Tone",                      { "음색",                        "音色" } },
        { "Clean",                     { "깨끗하게",                    "クリーン" } },
        { "Old sampler (warm)",        { "옛 샘플러 (따뜻하게)",        "ビンテージ（暖かい）" } },
        { "Old sampler (gritty)",      { "옛 샘플러 (거칠게)",          "ビンテージ（粗い）" } },
        { "Tap offset",                { "탭 보정",                     "タップ補正" } },
        { "Volume",                    { "전체 볼륨",                   "全体の音量" } },
        { "off",                       { "끔",                          "オフ" } },
        { "sec",                       { "초",                          "秒" } },
        { "chops",                     { "조각",                        "チョップ" } },
        { "Chop",                      { "조각",                        "チョップ" } },
        { "Delete",                    { "삭제",                        "削除" } },
        { "Language",                  { "언어",                        "言語" } },
        { "Loading...",                { "불러오는 중…",                "読み込み中…" } },
        { "Saved",                     { "저장됨",                      "保存しました" } },
        { "chops saved",               { "개 조각 저장",                "個のチョップを保存" } },
        { "Play Logic to start recording.\nHit a pad wherever you want a cut.", { "Logic을 재생하면 녹음이 시작됩니다.\n들으면서 자르고 싶은 순간에 패드를 치세요.", "Logicを再生すると録音が始まります。\n切りたい瞬間にパッドを叩いてください。" } },
        { "Drop an audio file here,\nor choose a track under Side Chain (top right) and press Record.", { "오디오 파일을 여기로 끌어다 놓거나,\n오른쪽 위 Side Chain에서 트랙을 고르고 녹음을 누르세요.", "オーディオファイルをここにドロップするか、\n右上のSide Chainでトラックを選んで録音を押してください。" } },
        { "Press Play, then hit a pad wherever you want a cut", { "재생을 누른 뒤, 자르고 싶은 순간에 패드를 치세요", "再生を押し、切りたい瞬間にパッドを叩いてください" } },
        { "No sound is coming in. Choose a track under Side Chain (top right).", { "소리가 들어오지 않습니다. 오른쪽 위 Side Chain에서 트랙을 고르세요.", "音が入っていません。右上のSide Chainでトラックを選んでください。" } },
        { "Play a part with chords or bass in Logic; 12 seconds are enough", { "Logic에서 화음이나 베이스가 있는 부분을 재생하세요. 12초면 됩니다", "Logicでコードやベースのある部分を再生してください。12秒で十分です" } },
        { "No key found. Try a part with chords or bass.", { "키를 찾지 못했습니다. 화음이나 베이스가 있는 부분에서 다시 해보세요.", "キーが見つかりません。コードやベースのある部分で試してください。" } },
        { "Nothing was recorded",      { "녹음된 소리가 없습니다",      "何も録音されていません" } },
        { "The recording could not be saved", { "녹음을 저장하지 못했습니다", "録音を保存できませんでした" } },
        { "The chops could not be saved", { "조각을 저장하지 못했습니다", "チョップを保存できませんでした" } },
        { "The pitch could not be processed", { "음정을 처리하지 못했습니다", "ピッチを処理できませんでした" } },
        { "Cannot read this file",     { "읽을 수 없는 파일",           "読み込めないファイル" } },
        { "File not found",            { "파일을 찾을 수 없음",         "ファイルが見つかりません" } },
        { "Only the first 6 minutes were loaded", { "앞 6분만 불러왔습니다", "最初の6分だけ読み込みました" } },
        // MPC display
        { "Ready to record",           { "녹음 대기",                   "録音待機" } },
        { "Chopping",                  { "차핑",                        "チョップ" } },
        { "Play Logic",                { "Logic을 재생하세요",          "Logicを再生" } },
        { "No sound yet",              { "소리 없음",                   "音がありません" } },
        { "Hit a pad to start",        { "패드를 치면 시작",            "パッドで開始" } },
        { "First pad starts",          { "첫 패드로 시작",              "最初のパッドで開始" } },
        { "In chop mode the first pad hit starts the music and becomes chop 1", { "차핑 모드에서 첫 패드를 치면 재생이 시작되고 그 자리가 1번 조각이 됩니다", "チョップモードで最初のパッドを叩くと再生が始まり、そこがチョップ1になります" } },
        { "Hit any pad to start, then hit a pad wherever you want a cut", { "아무 패드나 치면 재생이 시작됩니다. 그다음부터 치는 순간마다 잘립니다", "パッドを叩くと再生が始まります。その後は叩いた瞬間に分割します" } },
        { "Tune: play, pads: cut",     { "Tune: 재생 → 패드로 자르기",  "Tune: 再生 → パッドで分割" } },
        // tips
        { "Records the side-chain track; starts when Logic plays", { "사이드체인 트랙을 녹음합니다. Logic을 재생하면 시작됩니다", "Side Chainのトラックを録音します。Logicの再生で始まります" } },
        { "While the sample plays, every pad hit makes a cut", { "샘플이 재생되는 동안 패드를 칠 때마다 잘립니다", "再生中にパッドを叩くたびに分割します" } },
        { "Drag onto a Logic track or sampler; click to save to a folder", { "Logic 트랙이나 샘플러로 끌어다 놓으세요. 클릭하면 폴더에 저장합니다", "Logicのトラックやサンプラーへドラッグ。クリックでフォルダに保存" } },
        { "All: every pad. This pad: only the pad played last", { "전체: 모든 패드. 이 패드: 마지막에 친 패드만", "全体: すべてのパッド。このパッド: 最後に叩いたパッドのみ" } },
        { "Moves the sample to the song's key the short way and corrects its tuning", { "샘플을 곡의 키로 가깝게 옮기고 조율도 맞춥니다", "サンプルを曲のキーへ近い方向に移調し、チューニングも補正します" } },
        { "Finds the song's key from the Side Chain track", { "Side Chain 트랙을 듣고 곡의 키를 찾습니다", "Side Chainのトラックから曲のキーを検出します" } },
        { "Fits the sample to Logic's tempo", { "샘플 빠르기를 Logic 템포에 맞춥니다", "サンプルをLogicのテンポに合わせます" } },
        { "Longer or shorter without changing the pitch", { "음정은 그대로 두고 길이만 늘이거나 줄입니다", "ピッチを変えずに長さだけを変えます" } },
        { "On: the harder you hit, the louder. Off: always the same", { "켜면 세게 칠수록 크게, 끄면 항상 같은 크기로 납니다", "オン: 強く叩くほど大きく。オフ: 常に同じ音量" } },
        { "On: plays to the end. Off: plays while held", { "켜면 끝까지, 끄면 누르는 동안만 재생합니다", "オン: 最後まで再生。オフ: 押している間だけ再生" } },
        { "The 16 pads play the last chop at 16 pitches; pad 8 is the original", { "패드 16개로 마지막 조각을 16가지 음정으로 칩니다. 패드 8이 원래 음입니다", "16個のパッドで最後のチョップを16の音程で演奏。パッド8が原音" } },
        { "Hold a pad to repeat it in time", { "패드를 누르고 있으면 박자에 맞춰 반복합니다", "パッドを押し続けるとテンポに合わせて連打します" } },
        { "Raise this if your cuts keep landing late", { "계속 늦게 잘리면 값을 올리세요", "分割がいつも遅れるなら値を上げてください" } },
    };
    return t;
}

inline juce::PropertiesFile& store()
{
    static juce::PropertiesFile f ([] { juce::PropertiesFile::Options o; o.applicationName = "OrbitChop"; o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support"; o.folderName = "OrbitChop"; return o; }());
    return f;
}
inline int firstLanguage()      // the choice made while the plug-in was called PadChop still counts
{
    if (store().containsKey ("language")) return store().getIntValue ("language");
    const juce::PropertiesFile old (store().getFile().getParentDirectory().getSiblingFile ("PadChop").getChildFile ("PadChop.settings"), {});
    return old.getIntValue ("language", 0);
}
inline std::atomic<int>& chosen()     { static std::atomic<int> c { juce::jlimit (0, 3, firstLanguage()) }; return c; }
inline void choose (int id)           { chosen() = id; store().setValue ("language", id); store().saveIfNeeded(); }
inline int system()      // the Mac's language; also saved, because the MPC script reads this file
{
    static const int id = []
    {
        const auto l = juce::SystemStats::getDisplayLanguage().substring (0, 2);
        const int found = l == "ko" ? korean : l == "ja" ? japanese : english;
        if (store().getIntValue ("system", 0) != found) { store().setValue ("system", found); store().saveIfNeeded(); }
        return found;
    }();
    return id;
}
inline int current()                  { const int c = chosen(); return c != automatic ? c : system(); }
}
// Translates an English text
inline juce::String tr (const char* text)
{
    const auto key = juce::String::fromUTF8 (text);
    const int l = lang::current();
    if (l == lang::english) return key;
    const auto it = lang::table().find (key);
    jassert (it != lang::table().end());
    return it == lang::table().end() ? key : juce::String::fromUTF8 (it->second[l == lang::korean ? 0 : 1]);
}
