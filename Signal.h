#pragma once
#include <string_view>
#include <initializer_list>

// Match full accessible names only. Never search conversation text.
enum class Signal { Unknown, ChatGPT, Codex, Send, Stop, Voice, Dictation };
inline Signal classify(std::wstring_view name) {
    if (name == L"开始语音" || name == L"Start voice" || name == L"Start voice mode" || name == L"Start Voice Mode") return Signal::Voice;
    if (name == L"听写" || name == L"Dictate" || name == L"Dictation") return Signal::Dictation;
    for(auto prefix : {std::wstring_view(L"Switch mode, current mode: "),
                       std::wstring_view(L"Switch mode, Current mode: "),
                       std::wstring_view(L"Switch mode. Current mode: "),
                       std::wstring_view(L"Switch modes, current mode: ")}){
        if(name.substr(0,prefix.size())!=prefix)continue;
        auto suffix=name.substr(prefix.size());
        if(suffix==L"ChatGPT")return Signal::ChatGPT;
        if(suffix==L"Codex")return Signal::Codex;
    }
    if (name == L"ChatGPT" || name == L"切换模式，当前模式：ChatGPT") return Signal::ChatGPT;
    if (name == L"Codex" || name == L"切换模式，当前模式：Codex") return Signal::Codex;
    if (name == L"发送" || name == L"发送消息" || name == L"发送提示" ||
        name == L"Send" || name == L"Send message" || name == L"Send prompt")
        return Signal::Send;
    if (name == L"停止" || name == L"停止生成" || name == L"停止回复" ||
        name == L"停止响应" || name == L"Stop" || name == L"Stop generating" ||
        name == L"Stop streaming" || name == L"Stop response")
        return Signal::Stop;
    return Signal::Unknown;
}
inline const char* label(Signal s) {
    switch (s) {
        case Signal::ChatGPT: return "CHATGPT";
        case Signal::Codex: return "CODEX";
        case Signal::Send: return "SEND";
        case Signal::Stop: return "STOP";
        case Signal::Voice: return "VOICE";
        case Signal::Dictation: return "DICTATION";
        default: return "UNKNOWN";
    }
}

enum class PetState { Unknown, Idle, Ready, Busy };
// 保留你实测通过的三个分支。
inline PetState getPetState(Signal signal, bool enabled) {
    if (signal == Signal::Send && enabled == false) return PetState::Idle;
    if (signal == Signal::Send && enabled == true) return PetState::Ready;
    if (signal == Signal::Stop && enabled == true) return PetState::Busy;
    return PetState::Unknown;
}
inline const char* petStateLabel(PetState s) {
    switch (s) {
        case PetState::Idle: return "IDLE";
        case PetState::Ready: return "READY";
        case PetState::Busy: return "BUSY";
        default: return "UNKNOWN";
    }
}

// 遍历时只收集证据。全部看完后再判定，避免按钮先后次序影响结果。
struct Actions {
    int primary=0, voices=0, dictations=0;
    Signal action=Signal::Unknown;
    bool enabled=false, voiceEnabled=false;
    void add(Signal sig, bool on) {
        if (sig==Signal::Dictation) ++dictations;
        if (sig==Signal::Voice) { ++voices; voiceEnabled=on; }
        if (sig==Signal::Send || sig==Signal::Stop) {
            ++primary; action=sig; enabled=on;
        }
    }
    static bool supportsVoice(Signal mode) {
        return mode==Signal::ChatGPT || mode==Signal::Codex;
    }
    int matches(Signal mode) const {
        if (primary) return primary;
        return supportsVoice(mode) ? voices : 0;
    }
    PetState decide(Signal mode) const {
        if (primary>1) return PetState::Unknown;
        if (primary==1) return getPetState(action,enabled);
        if (supportsVoice(mode) && voices==1 && voiceEnabled)
            return PetState::Idle;
        return PetState::Unknown;
    }
};
