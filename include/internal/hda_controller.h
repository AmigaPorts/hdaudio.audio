/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <exec/types.h>

struct ExecBase;
struct Library;
struct Task;
struct HdaController;

struct HdaController* hdaOpen(struct ExecBase* SysBase, struct Library* PCIEBase);
BOOL hdaStart(struct HdaController* card, ULONG frames, struct Task* worker, ULONG signal_mask);
BOOL hdaSubmit(struct HdaController* card, const WORD* stereo, ULONG frames);
void hdaStop(struct HdaController* card);
void hdaClose(struct HdaController* card);
