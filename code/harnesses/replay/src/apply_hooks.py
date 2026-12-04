#!/usr/bin/env python3
"""Insert replayObserve() stage timers into the COPY of the Prysm blockchain
package. Every replacement must match exactly once; the script is idempotent
(a second run finds the markers already present and exits 0).

usage: apply_hooks.py <prysm-root>
"""
import sys
from pathlib import Path

root = Path(sys.argv[1])
pkg = root / 'beacon-chain/blockchain'
edits = {
    'receive_block.go': [
        # GetBlockPreState
        ("\tpreState, err := s.GetBlockPreState(ctx, roblock)\n\tif err != nil {\n\t\treturn errors.Wrap(err, \"could not get block's prestate\")\n\t}\n",
         "\tpreStateStart := time.Now()\n\tpreState, err := s.GetBlockPreState(ctx, roblock)\n\treplayObserve(\"get_prestate\", preStateStart)\n\tif err != nil {\n\t\treturn errors.Wrap(err, \"could not get block's prestate\")\n\t}\n"),
        # validateExecutionAndConsensus (parallel ST + EL)
        ("\tcurrentCheckpoints := s.saveCurrentCheckpoints(preState)\n\tpostState, isValidPayload, err := s.validateExecutionAndConsensus(ctx, preState, roblock)\n",
         "\tcurrentCheckpoints := s.saveCurrentCheckpoints(preState)\n\tvecStart := time.Now()\n\tpostState, isValidPayload, err := s.validateExecutionAndConsensus(ctx, preState, roblock)\n\treplayObserve(\"validate_execution_and_consensus\", vecStart)\n"),
        # savePostStateInfo
        ("\tif err := s.savePostStateInfo(ctx, blockRoot, blockCopy, postState); err != nil {\n\t\treturn errors.Wrap(err, \"could not save post state info\")\n\t}\n",
         "\tsaveStart := time.Now()\n\tif err := s.savePostStateInfo(ctx, blockRoot, blockCopy, postState); err != nil {\n\t\treturn errors.Wrap(err, \"could not save post state info\")\n\t}\n\treplayObserve(\"save_post_state\", saveStart)\n"),
        # postBlockProcess call
        ("\tif err := s.postBlockProcess(args); err != nil {\n\t\terr := errors.Wrap(err, \"could not process block\")\n",
         "\tpbpStart := time.Now()\n\tif err := s.postBlockProcess(args); err != nil {\n\t\treplayObserve(\"post_block_process\", pbpStart)\n\t\terr := errors.Wrap(err, \"could not process block\")\n"),
        ("\tif err := s.updateCheckpoints(ctx, currentCheckpoints, preState, postState, blockRoot); err != nil {\n\t\treturn errors.Wrap(err, \"update checkpoints\")\n\t}\n",
         "\treplayObserve(\"post_block_process\", pbpStart)\n\tucStart := time.Now()\n\tif err := s.updateCheckpoints(ctx, currentCheckpoints, preState, postState, blockRoot); err != nil {\n\t\treturn errors.Wrap(err, \"update checkpoints\")\n\t}\n\treplayObserve(\"update_checkpoints\", ucStart)\n"),
        # tail of ReceiveBlock
        ("\tif err := s.prunePostBlockOperationPools(ctx, blockCopy, blockRoot); err != nil {\n\t\tlog.WithError(err).Error(\"Could not prune canonical objects from pool \")\n\t}\n",
         "\ttailStart := time.Now()\n\tif err := s.prunePostBlockOperationPools(ctx, blockCopy, blockRoot); err != nil {\n\t\tlog.WithError(err).Error(\"Could not prune canonical objects from pool \")\n\t}\n\treplayObserve(\"prune_op_pools\", tailStart)\n"),
        ("\ts.reportPostBlockProcessing(blockCopy, blockRoot, receivedTime, daWaitedTime)\n\treturn nil\n}\n",
         "\treportStart := time.Now()\n\ts.reportPostBlockProcessing(blockCopy, blockRoot, receivedTime, daWaitedTime)\n\treplayObserve(\"report_post_block\", reportStart)\n\treturn nil\n}\n"),
        # handleDA
        ("\telapsed := time.Since(start)\n\tif err == nil {\n\t\tdataAvailWaitedTime.Observe(float64(elapsed.Milliseconds()))\n\t}\n",
         "\telapsed := time.Since(start)\n\treplayObserve(\"data_availability\", start)\n\tif err == nil {\n\t\tdataAvailWaitedTime.Observe(float64(elapsed.Milliseconds()))\n\t}\n"),
        # validateStateTransition
        ("\tstateTransitionStartTime := time.Now()\n\tpostState, err := transition.ExecuteStateTransition(ctx, preState, signed)\n\tif err != nil {\n",
         "\tstateTransitionStartTime := time.Now()\n\tpostState, err := transition.ExecuteStateTransition(ctx, preState, signed)\n\treplayObserve(\"state_transition\", stateTransitionStartTime)\n\tif err != nil {\n"),
        # validateExecutionOnBlock
        ("\tisValidPayload, err := s.notifyNewPayload(ctx, ver, header, block)\n\tif err != nil {\n\t\ts.cfg.ForkChoiceStore.Lock()\n",
         "\tnpStart := time.Now()\n\tisValidPayload, err := s.notifyNewPayload(ctx, ver, header, block)\n\treplayObserve(\"execution_new_payload\", npStart)\n\tif err != nil {\n\t\ts.cfg.ForkChoiceStore.Lock()\n"),
    ],
    'forkchoice_update_execution.go': [
        ("\tfcuArgs, err := s.getFCUArgs(cfg)\n\tif err != nil {\n\t\tlog.WithError(err).Error(\"Could not get forkchoice update argument\")\n\t\treturn\n\t}\n",
         "\tfcuArgsStart := time.Now()\n\tfcuArgs, err := s.getFCUArgs(cfg)\n\treplayObserve(\"fcu_get_args\", fcuArgsStart)\n\tif err != nil {\n\t\tlog.WithError(err).Error(\"Could not get forkchoice update argument\")\n\t\treturn\n\t}\n"),
        ("\tif s.isNewHead(fcuArgs.headRoot) {\n\t\tif err := s.saveHead(cfg.ctx, fcuArgs.headRoot, fcuArgs.headBlock, fcuArgs.headState); err != nil {\n\t\t\tlog.WithError(err).Error(\"Could not save head\")\n\t\t}\n\t\ts.pruneAttsFromPool(s.ctx, fcuArgs.headState, fcuArgs.headBlock)\n",
         "\tif s.isNewHead(fcuArgs.headRoot) {\n\t\tsaveHeadStart := time.Now()\n\t\tif err := s.saveHead(cfg.ctx, fcuArgs.headRoot, fcuArgs.headBlock, fcuArgs.headState); err != nil {\n\t\t\tlog.WithError(err).Error(\"Could not save head\")\n\t\t}\n\t\treplayObserve(\"save_head\", saveHeadStart)\n\t\tpruneStart := time.Now()\n\t\ts.pruneAttsFromPool(s.ctx, fcuArgs.headState, fcuArgs.headBlock)\n\t\treplayObserve(\"prune_atts_from_pool\", pruneStart)\n"),
    ],
    'head.go': [
        ("\t\"fmt\"\n", "\t\"fmt\"\n\t\"time\"\n"),
        ("\tif err := s.setHead(newHead); err != nil {\n\t\treturn errors.Wrap(err, \"could not set head\")\n\t}\n\n\t// Save the new head root to DB.\n\tif err := s.cfg.BeaconDB.SaveHeadBlockRoot(ctx, newHeadRoot); err != nil {\n\t\treturn errors.Wrap(err, \"could not save head root in DB\")\n\t}\n",
         "\tsetHeadStart := time.Now()\n\tif err := s.setHead(newHead); err != nil {\n\t\treturn errors.Wrap(err, \"could not set head\")\n\t}\n\treplayObserve(\"set_head\", setHeadStart)\n\n\t// Save the new head root to DB.\n\tsaveRootStart := time.Now()\n\tif err := s.cfg.BeaconDB.SaveHeadBlockRoot(ctx, newHeadRoot); err != nil {\n\t\treturn errors.Wrap(err, \"could not save head root in DB\")\n\t}\n\treplayObserve(\"save_head_root_db\", saveRootStart)\n"),
    ],
    'process_block.go': [
        ("\terr := s.cfg.ForkChoiceStore.InsertNode(ctx, cfg.postState, cfg.roblock)\n\tif err != nil {\n\t\t// Do not use parent context in the event it deadlined\n",
         "\tfcInsertStart := time.Now()\n\terr := s.cfg.ForkChoiceStore.InsertNode(ctx, cfg.postState, cfg.roblock)\n\treplayObserve(\"forkchoice_insert\", fcInsertStart)\n\tif err != nil {\n\t\t// Do not use parent context in the event it deadlined\n"),
        ("\tif err := s.handleBlockAttestations(ctx, cfg.roblock.Block(), cfg.postState); err != nil {\n\t\treturn errors.Wrap(err, \"could not handle block's attestations\")\n\t}\n",
         "\tfcAttStart := time.Now()\n\tif err := s.handleBlockAttestations(ctx, cfg.roblock.Block(), cfg.postState); err != nil {\n\t\treturn errors.Wrap(err, \"could not handle block's attestations\")\n\t}\n\treplayObserve(\"forkchoice_attestations\", fcAttStart)\n"),
        ("\tstart := time.Now()\n\tcfg.headRoot, err = s.cfg.ForkChoiceStore.Head(ctx)\n\tif err != nil {\n\t\tlog.WithError(err).Warn(\"Could not update head\")\n\t}\n\tnewBlockHeadElapsedTime.Observe(float64(time.Since(start).Milliseconds()))\n",
         "\tstart := time.Now()\n\tcfg.headRoot, err = s.cfg.ForkChoiceStore.Head(ctx)\n\tif err != nil {\n\t\tlog.WithError(err).Warn(\"Could not update head\")\n\t}\n\tnewBlockHeadElapsedTime.Observe(float64(time.Since(start).Milliseconds()))\n\treplayObserve(\"forkchoice_head\", start)\n"),
        ("\tif cfg.roblock.Version() < version.Gloas {\n\t\ts.sendFCU(cfg)\n\t} else if s.isNewHead(cfg.headRoot) {\n",
         "\tif cfg.roblock.Version() < version.Gloas {\n\t\tfcuStart := time.Now()\n\t\ts.sendFCU(cfg)\n\t\treplayObserve(\"send_fcu_and_save_head\", fcuStart)\n\t} else if s.isNewHead(cfg.headRoot) {\n"),
        # v3: batch import path (onBlockBatch -> areSidecarsAvailable) ignores the caller's
        # AvailabilityChecker for Fulu blocks and waits on the data-column storage; let the
        # harness route that check through its mocked checker (nil in production).
        ("\t\tif len(kzgCommitments) == 0 {\n\t\t\treturn nil\n\t\t}\n\t\tif err := s.areDataColumnsAvailable(ctx, roBlock.Root(), slot); err != nil {\n",
         "\t\tif len(kzgCommitments) == 0 {\n\t\t\treturn nil\n\t\t}\n\t\tif f := replayDataColumnCheck; f != nil {\n\t\t\treturn f(ctx, avs, roBlock)\n\t\t}\n\t\tif err := s.areDataColumnsAvailable(ctx, roBlock.Root(), slot); err != nil {\n"),
    ],
}
changed = 0
for name, pairs in edits.items():
    p = pkg / name
    text = p.read_text()
    for old, new in pairs:
        if new in text:
            continue  # already applied
        n = text.count(old)
        if n != 1:
            sys.exit(f'{name}: expected exactly one match, found {n} for:\n{old}')
        text = text.replace(old, new)
        changed += 1
    p.write_text(text)
hooks = Path(__file__).resolve().parent / 'blockchain/replay_hooks.go'
(pkg / 'replay_hooks.go').write_text(hooks.read_text())
print(f'apply_hooks: {changed} replacements applied, replay_hooks.go installed')
