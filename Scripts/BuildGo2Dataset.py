#!/usr/bin/env python3

from __future__ import annotations

import argparse
import json
import shutil
from pathlib import Path

import pyarrow as pa
import pyarrow.parquet as pq


CAMERAS = ["front", "rear", "left", "right"]


def load_jsonl(path: Path) -> list[dict]:
    rows: list[dict] = []
    if not path.exists():
        return rows
    with path.open("r", encoding="utf-8") as handle:
        for line in handle:
            line = line.strip()
            if line:
                rows.append(json.loads(line))
    return rows


def write_json(path: Path, payload: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as handle:
        json.dump(payload, handle, ensure_ascii=False, indent=2)


def write_jsonl(path: Path, rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as handle:
        for row in rows:
            handle.write(json.dumps(row, ensure_ascii=False))
            handle.write("\n")


def copy_if_exists(source: Path, destination: Path) -> None:
    if source.exists():
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)


def build_scene(raw_scene_dir: Path, output_root: Path) -> None:
    scene_name = raw_scene_dir.name
    scene_output_dir = output_root / scene_name
    data_dir = scene_output_dir / "data" / "chunk-000"
    meta_dir = scene_output_dir / "meta"
    video_dir = scene_output_dir / "videos" / "chunk-000"
    image_dir = scene_output_dir / "images" / "chunk-000"

    data_dir.mkdir(parents=True, exist_ok=True)
    meta_dir.mkdir(parents=True, exist_ok=True)
    video_dir.mkdir(parents=True, exist_ok=True)
    image_dir.mkdir(parents=True, exist_ok=True)

    episode_summaries: list[dict] = []
    extras_rows: list[dict] = []

    for episode_dir in sorted(p for p in raw_scene_dir.iterdir() if p.is_dir() and p.name.startswith("episode_")):
        episode_index = int(episode_dir.name.split("_")[-1])
        episode_name = f"episode_{episode_index:06d}"

        frames = load_jsonl(episode_dir / "frames.jsonl")
        events = load_jsonl(episode_dir / "events.jsonl")
        meta = json.loads((episode_dir / "episode_meta.json").read_text(encoding="utf-8")) if (episode_dir / "episode_meta.json").exists() else {}

        if frames:
            pq.write_table(pa.Table.from_pylist(frames), data_dir / f"{episode_name}.parquet")

        write_jsonl(meta_dir / "events" / f"{episode_name}.jsonl", events)

        for camera in CAMERAS:
            copy_if_exists(
                episode_dir / "rgb" / f"{camera}.mp4",
                video_dir / f"observation.images.{camera}" / f"{episode_name}.mp4",
            )

            source_depth_dir = episode_dir / "depth" / camera
            target_depth_dir = image_dir / f"observation.depth.{camera}" / episode_name
            if source_depth_dir.exists():
                target_depth_dir.mkdir(parents=True, exist_ok=True)
                for png_path in sorted(source_depth_dir.glob("*.png")):
                    shutil.copy2(png_path, target_depth_dir / png_path.name)

        frame_count = len(frames)
        sim_duration = 0.0
        if frame_count >= 2:
            sim_duration = frames[-1].get("timestamp_sim_sec", 0.0) - frames[0].get("timestamp_sim_sec", 0.0)

        episode_summaries.append(
            {
                "episode_index": episode_index,
                "scene_description": scene_name,
                "frame_count": frame_count,
                "duration_sec": sim_duration,
                "data_path": f"data/chunk-000/{episode_name}.parquet",
            }
        )

        extras_row: dict = {"episode_index": episode_index}
        for camera in CAMERAS:
            extras_row[f"K_{camera}"] = meta.get(f"K_{camera}")
            extras_row[f"sx_{camera}"] = meta.get(f"sx_{camera}")
            extras_row[f"sy_{camera}"] = meta.get(f"sy_{camera}")
        extras_rows.append(extras_row)

    if extras_rows:
        pq.write_table(pa.Table.from_pylist(extras_rows), scene_output_dir / "episodes_extras.parquet")

    write_json(
        meta_dir / "info.json",
        {
            "dataset_name": "go2_raw_dataset",
            "format": "lerobot-compatible",
            "scene_description": scene_name,
            "num_episodes": len(episode_summaries),
        },
    )
    write_jsonl(meta_dir / "episodes.jsonl", episode_summaries)
    copy_if_exists(raw_scene_dir / "pointcloud.ply", scene_output_dir / "pointcloud.ply")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build a Go2 dataset from raw UE recordings.")
    parser.add_argument("--raw-root", default="Saved/Go2Raw", help="Root directory containing raw scene_description folders.")
    parser.add_argument("--output-root", default="../dataset", help="Output dataset root.")
    parser.add_argument("--scene", default="", help="Optional single scene_description directory to package.")
    args = parser.parse_args()

    raw_root = Path(args.raw_root).resolve()
    output_root = Path(args.output_root).resolve()
    output_root.mkdir(parents=True, exist_ok=True)

    if args.scene:
        scene_dirs = [raw_root / args.scene]
    else:
        scene_dirs = sorted(p for p in raw_root.iterdir() if p.is_dir())

    for scene_dir in scene_dirs:
        if scene_dir.exists():
            build_scene(scene_dir, output_root)


if __name__ == "__main__":
    main()
