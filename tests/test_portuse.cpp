// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S7.18-modules (unit part): every socket has its use text (PortUse.h), one line, ending without a full stop.
#include "dsp/PortUse.h"
#include <cstdio>

int main()
{
    int fails = 0;
    const auto check = [&](std::string_view name, std::string_view use)
    {
        if (use.empty() || use.find('\n') != std::string_view::npos || use.back() == '.')
        {
            std::printf("FAIL %.*s: '%.*s'\n", static_cast<int>(name.size()), name.data(), static_cast<int>(use.size()),
                        use.data());
            ++fails;
        }
    };
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        check(lmw::dsp::inputNames[static_cast<std::size_t>(i)], lmw::dsp::inputUse[static_cast<std::size_t>(i)]);
    }
    for (int o = 0; o < lmw::dsp::numOutputs; ++o)
    {
        check(lmw::dsp::outputNames[static_cast<std::size_t>(o)], lmw::dsp::outputUse[static_cast<std::size_t>(o)]);
    }
    std::printf("%d inputs, %d outputs, %d fails\n", lmw::dsp::numInputs, lmw::dsp::numOutputs, fails);
    return fails == 0 ? 0 : 1;
}
