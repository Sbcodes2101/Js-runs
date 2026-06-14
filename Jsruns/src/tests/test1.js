// ── 1. Fibonacci (Recursion)
function fibonacci(n) {
    if (n <= 1) return n;
    return fibonacci(n - 1) + fibonacci(n - 2);
}
console.log("Fib(10): " + fibonacci(10));

// ── 2. FizzBuzz
for (let i = 1; i <= 15; i++) {
    if (i % 15 === 0) console.log("FizzBuzz");
    else if (i % 3 === 0) console.log("Fizz");
    else if (i % 5 === 0) console.log("Buzz");
    else console.log(i);
}

// ── 3. Find largest number in array
const nums = [3, 7, 2, 19, 5, 11];
const largest = nums.reduce((max, n) => n > max ? n : max, nums[0]);
console.log("Largest: " + largest);

// ── 4. Count vowels in a string
function countVowels(str) {
    return str.toLowerCase().split("").filter(c => "aeiou".includes(c)).length;
}
console.log("Vowels in 'Hello World': " + countVowels("Hello World"));

// ── 5. Reverse words in a sentence
const sentence = "Hello World from JSRun";
const reversed = sentence.split(" ").reverse().join(" ");
console.log("Reversed words: " + reversed);

// ── 6. Check prime number
function isPrime(n) {
    if (n < 2) return false;
    for (let i = 2; i <= Math.floor(Math.sqrt(n)); i++) {
        if (n % i === 0) return false;
    }
    return true;
}
console.log("Is 17 prime: " + isPrime(17));
console.log("Is 20 prime: " + isPrime(20));

// ── 7. Object + methods
const person = {
    name: "Alice",
    age: 25,
    greet: function() {
        return "Hi I am " + person.name + " and I am " + person.age;
    }
};
console.log(person.greet());

// ── 8. Factorial using arrow function
const factorial = n => n <= 1 ? 1 : n * factorial(n - 1);
console.log("7! = " + factorial(7));