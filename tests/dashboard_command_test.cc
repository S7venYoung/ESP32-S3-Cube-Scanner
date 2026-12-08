#include "../main/scanner/dashboard_command.h"
#include <cassert>

int main() {
    using Command = DashboardVoiceCommand;
    for (const auto* text : {"切换迈克主题", "你好小智，切换麦金塔主题。", "请切换到 Mac 主题", "换成macintosh主题"})
        assert(DashboardVoiceIntent(text) == Command::Macintosh);
    assert(DashboardVoiceIntent("切换Codex主题") == Command::Codex);
    assert(DashboardVoiceIntent("你好小智，切换街机主题。") == Command::Arcade);
    assert(DashboardVoiceIntent("切换到格斗主题") == Command::Arcade);
    assert(DashboardVoiceIntent("切换黑猫主题") == Command::Kurocat);
    assert(DashboardVoiceIntent("切换到白天黑猫主题") == Command::KurocatDay);
    assert(DashboardVoiceIntent("请切换到 kurocat day") == Command::KurocatDay);
    for (const auto* text : {"不要切换迈克主题", "怎么切换迈克主题？", "麦金塔主题", "切换迈克主题是什么", ""})
        assert(DashboardVoiceIntent(text) == Command::None);
}
