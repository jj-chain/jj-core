// Checks that every relative link to a file or folder in the documents leads somewhere.
// Run: cargo test --release --test document_links
use std::path::Path;

fn documents(root: &Path, folder: &Path, out: &mut Vec<String>) {
    for entry in std::fs::read_dir(folder).unwrap() {
        let entry = entry.unwrap();
        let path = entry.path();
        let kind = entry.file_type().unwrap();
        if kind.is_dir() {
            let name = entry.file_name();
            if !["third_party", "target", ".git", "node_modules"].iter().any(|skip| name == *skip) {
                documents(root, &path, out);
            }
        } else if kind.is_file() && path.extension().is_some_and(|ext| ext == "md") {
            let relative = path.strip_prefix(root).unwrap().to_str().unwrap().replace('\\', "/");
            out.push(relative);
        }
    }
}

fn strip_inline_code(line: &str) -> String {
    let mut out = String::with_capacity(line.len());
    let mut rest = line;
    while let Some(open) = rest.find('`') {
        out.push_str(&rest[..open]);
        let after_open = &rest[open + 1..];
        if let Some(close) = after_open.find('`') {
            out.push(' ');
            rest = &after_open[close + 1..];
        } else {
            out.push('`');
            out.push_str(after_open);
            return out;
        }
    }
    out.push_str(rest);
    out
}

fn links(text: &str) -> Vec<(usize, String)> {
    let mut found = Vec::new();
    let mut block = false;
    for (i, line) in text.lines().enumerate() {
        if line.trim_start().starts_with("```") {
            block = !block;
            continue;
        }
        if block {
            continue;
        }
        let cleaned = strip_inline_code(line);
        let mut rest = cleaned.as_str();
        while let Some(start) = rest.find("](") {
            let after = &rest[start + 2..];
            let Some(end) = after.find(')') else { break };
            let target = &after[..end];
            rest = &after[end + 1..];
            if target.starts_with("http://") || target.starts_with("https://") || target.starts_with("mailto:") {
                continue;
            }
            let file = target.split('#').next().unwrap_or("");
            if !file.is_empty() {
                found.push((i + 1, file.to_string()));
            }
        }
    }
    found
}

fn broken(document: &str, text: &str) -> Vec<String> {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    let base = root.join(document);
    let folder = base.parent().unwrap_or(root);
    links(text)
        .into_iter()
        .filter(|(_, file)| !folder.join(file).exists())
        .map(|(line, file)| format!("{}:{}: {}", document, line, file))
        .collect()
}

#[test]
fn every_link_to_a_file_leads_somewhere() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut docs = Vec::new();
    documents(root, root, &mut docs);
    docs.sort();
    assert!(docs.len() > 10, "documents: {:?}", docs);
    let mut count = 0;
    let mut wrong = Vec::new();
    for document in &docs {
        let text = std::fs::read_to_string(root.join(document)).unwrap();
        count += links(&text).len();
        wrong.extend(broken(document, &text));
    }
    assert!(count > 50, "only {} links", count);
    assert!(wrong.is_empty(), "links not found:\n{}", wrong.join("\n"));
}

#[test]
fn a_broken_link_is_found() {
    let text = "[a](LICENSE) [b](#a-heading) [c](README.md#build) [d](https://example.org/x) [e](docs)\n[`f`](no-such-file.md) `[g](in-backquotes.md)`\n```\n[h](in-a-code-block.md)\n```\n[i](docs/no-such-file.md#a-heading)\n";
    assert_eq!(broken("README.md", text), ["README.md:2: no-such-file.md", "README.md:6: docs/no-such-file.md"]);
    assert_eq!(broken("docs/TESTNET.md", "[a](../LICENSE) [b](LICENSE)"), ["docs/TESTNET.md:1: LICENSE"]);
}
