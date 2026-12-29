// Checks how the node reads options and values from a command line.
// Run: cargo test --release --test node_options
use jj_core::node::options;
use std::collections::HashMap;

fn check(words: &[&str], expected: &[(&str, &str)]) {
    let expected: HashMap<String, String> = expected.iter().map(|&(name, value)| (String::from(name), String::from(value))).collect();
    let actual = options(words.iter().map(|word| String::from(*word)).collect());
    assert_eq!(actual, expected, "words: {:?}", words);
}

#[test]
fn an_option_takes_the_next_word_as_its_value() {
    check(&["--port", "7801"], &[("port", "7801")]);
    check(&["--port", "7801", "--mine", "0"], &[("port", "7801"), ("mine", "0")]);
    check(&["--data", "my folder/node 1"], &[("data", "my folder/node 1")]);
    check(&["--difficulty", "-5"], &[("difficulty", "-5")]);
    check(&["--network", ""], &[("network", "")]);
}

#[test]
fn an_option_without_a_value_counts_as_1() {
    check(&["--mine"], &[("mine", "1")]);
    check(&["--mine", "--port", "7801"], &[("mine", "1"), ("port", "7801")]);
    check(&["--port", "7801", "--mine"], &[("port", "7801"), ("mine", "1")]);
}

#[test]
fn the_last_one_of_two_equal_options_counts() {
    check(&["--port", "7801", "--port", "7802"], &[("port", "7802")]);
    check(&["--mine", "0", "--mine"], &[("mine", "1")]);
}

#[test]
fn a_word_that_belongs_to_no_option_is_left_out() {
    check(&[], &[]);
    check(&["node"], &[]);
    check(&["node", "--port", "7801", "more"], &[("port", "7801")]);
    check(&["-port", "7801"], &[]);
}
