#pragma once
#include <string>

namespace scara
{
bool UciPipe_open(const std::string &directory);
// 发送命令，同时给本次回复设置完整的截止时间。
bool UciPipe_write(const std::string &text, int timeoutMs = 5000);
bool UciPipe_readLine(std::string &line);
void UciPipe_close();
}
