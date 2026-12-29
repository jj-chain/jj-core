// Checks that the vector files are named in their README, and that its table rows name existing files.
// Run: cargo test --release --test vectors_readme
use std::path::Path;

fn fits(name: &str, file: &str) -> bool {
    match name.split_once('*') {
        Some((before, after)) => file.starts_with(before) && file.ends_with(after),
        None => name == file,
    }
}

fn not_named(readme: &str, files: &[String]) -> Vec<String> {
    let mut names = Vec::new();
    for mut line in readme.lines() {
        while let Some((_, rest)) = line.split_once('`') {
            let Some((name, after)) = rest.split_once('`') else { break };
            names.push(name);
            line = after;
        }
    }
    files.iter().filter(|file| !names.iter().any(|name| fits(name, file))).cloned().collect()
}

fn not_there(readme: &str, files: &[String]) -> Vec<String> {
    readme.lines().filter_map(|line| line.strip_prefix("| `")?.split_once('`').map(|(name, _)| name))
        .filter(|name| !files.iter().any(|file| fits(name, file))).map(String::from).collect()
}

#[test]
fn every_vector_file_is_named() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/vectors");
    let readme = std::fs::read_to_string(root.join("README.md")).unwrap();
    let mut files = Vec::new();
    for folder in [root.clone(), root.join("spec")] {
        for entry in std::fs::read_dir(folder).unwrap() {
            let entry = entry.unwrap();
            if !entry.file_type().unwrap().is_file() { continue; }
            let name = entry.file_name().into_string().unwrap();
            if name != "README.md" { files.push(name); }
        }
    }
    files.sort();
    assert!(files.len() > 30, "vector files: {:?}", files);
    let missing = not_named(&readme, &files);
    assert!(missing.is_empty(), "not named in README.md: {:?}", missing);
    let missing = not_there(&readme, &files);
    assert!(missing.is_empty(), "named in README.md but not there: {:?}", missing);
}

#[test]
fn a_missing_name_is_found() {
    let readme = "| `a.json` | one |\n| `chain-*.json` | many |\nSee `LICENSE-x`.\n";
    let files: Vec<String> = ["LICENSE-x", "b.json", "chain-1.json", "chain-2.txt"].map(String::from).to_vec();
    assert_eq!(not_named(readme, &files), ["b.json", "chain-2.txt"]);
    assert_eq!(not_there(readme, &files), ["a.json"]);
}
