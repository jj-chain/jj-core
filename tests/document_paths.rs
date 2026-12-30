// Checks the repository paths named in backquotes or code blocks of the documents.
// Run: cargo test --release --test document_paths
use std::path::Path;

const PREFIXES: &[&str] = &["src/", "tests/", "docs/", "scripts/", "assets/", "picture/", "ops/", "fuzz/", "third_party/", ".github/"];
const EXCEPTIONS: &[(&str, &str)] = &[
    ("docs/RELEASING.md", "docs/release-signers"), // The document says this file does not exist yet.
    ("tests/vectors/README.md", "tests/vectors/cacophony.txt"), // A file inside the snow crate, not in this repository.
];

fn documents(root: &Path, folder: &Path, out: &mut Vec<String>) {
    for entry in std::fs::read_dir(folder).unwrap() {
        let entry = entry.unwrap();
        let path = entry.path();
        let kind = entry.file_type().unwrap();
        if kind.is_dir() {
            let name = entry.file_name();
            if !["third_party", "target", ".git", "node_modules"].iter().any(|skip| name == *skip) { documents(root, &path, out); }
        } else if kind.is_file() && path.extension().is_some_and(|ext| ext == "md") {
            let relative = path.strip_prefix(root).unwrap().to_str().unwrap().replace('\\', "/");
            if relative != "tests/TEST-SOURCES.md" { out.push(relative); }
        }
    }
}

fn paths(text: &str) -> Vec<(usize, &str)> {
    let mut found = Vec::new();
    let mut block = false;
    for (i, line) in text.lines().enumerate() {
        if line.trim_start().starts_with("```") { block = !block; continue; }
        let pieces: Vec<&str> = if block { vec![line] } else { line.split('`').skip(1).step_by(2).collect() };
        for piece in pieces {
            for word in piece.split_whitespace() {
                let word = word.trim_matches(&['"', '\'', '(', ')', ',', ';', ':'][..]);
                if PREFIXES.iter().any(|prefix| word.starts_with(prefix)) && !word.contains(&['*', '<', '{', '$'][..]) { found.push((i + 1, word)); }
            }
        }
    }
    found
}

fn missing(document: &str, text: &str) -> Vec<String> {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    paths(text).into_iter().filter(|(_, path)| !EXCEPTIONS.contains(&(document, *path)) && !root.join(path).exists())
        .map(|(line, path)| format!("{}:{}: {}", document, line, path)).collect()
}

#[test]
fn every_path_in_the_documents_exists() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut docs = Vec::new();
    documents(root, root, &mut docs);
    docs.sort();
    assert!(docs.len() > 10, "documents: {:?}", docs);
    let mut count = 0;
    let mut wrong = Vec::new();
    for document in &docs {
        let text = std::fs::read_to_string(root.join(document)).unwrap();
        count += paths(&text).len();
        wrong.extend(missing(document, &text));
    }
    assert!(count > 100, "only {} paths", count);
    assert!(wrong.is_empty(), "paths not found:\n{}", wrong.join("\n"));
}

#[test]
fn a_wrong_path_is_found() {
    let text = "See `src/lib.rs`, `tests/e2e/bridge-*.mjs` and `scripts/repro-build.sh --commit <hash>`.\n`docs/no-such.md` and src/not-in-backquotes.rs\n```\nnode tests/e2e/no-such.mjs --live   # and src/no-such.rs\n```\n";
    assert_eq!(missing("README.md", text), ["README.md:2: docs/no-such.md", "README.md:4: tests/e2e/no-such.mjs", "README.md:4: src/no-such.rs"]);
}
