import { request } from './request.js';

const get = id => document.getElementById(id);
const account = get('account');
const accountButton = get('account-button');
const accountForm = get('account-form');
const accountStatus = get('account-status');
const accountSwitch = get('account-switch');
const accountLogout = get('account-logout');
const password = get('password');
let username = null;
let registering = false;
let accountBusy = false;

function renderAccount() {
    accountButton.querySelector('span').textContent = username ? 'Account' : 'Login';
    get('account-title').textContent = username ? `Signed in as ${username}` : registering ? 'Create a local account' : 'Sign in';
    accountForm.hidden = accountSwitch.hidden = Boolean(username);
    accountLogout.hidden = !username;
    accountSwitch.textContent = registering ? 'Back to sign in' : 'Create an account';
    get('account-submit').textContent = registering ? 'Create account' : 'Sign in';
    get('account-hint').hidden = !registering;
    password.minLength = registering ? 7 : 1;
    password.autocomplete = registering ? 'new-password' : 'current-password';
}

async function updateAccount(path, options) {
    accountBusy = true;
    for (const control of [...accountForm.elements, accountSwitch, accountLogout]) control.disabled = true;
    accountStatus.textContent = '';
    try {
        ({ username } = await request(path, options));
        if (username && options) {
            const session = await request('/api/account');
            username = session.username;
            if (!username) throw new Error('The browser did not accept the session cookie. Open the app on localhost and allow cookies.');
        }
        renderAccount();
        if (options) accountStatus.textContent = username ? 'Signed in successfully.' : 'Signed out.';
    } catch (error) {
        renderAccount();
        accountStatus.textContent = error.message;
    } finally {
        accountBusy = false;
        for (const control of [...accountForm.elements, accountSwitch, accountLogout]) control.disabled = false;
    }
}

accountButton.addEventListener('click', () => {
    registering = false;
    renderAccount();
    account.showModal();
    if (!accountBusy) void updateAccount('/api/account');
});
accountSwitch.addEventListener('click', () => {
    registering = !registering;
    password.value = '';
    accountStatus.textContent = '';
    renderAccount();
    get('username').focus();
});
accountForm.addEventListener('submit', event => {
    event.preventDefault();
    if (accountBusy) return;
    const body = JSON.stringify(Object.fromEntries(new FormData(accountForm)));
    password.value = '';
    void updateAccount(`/api/account/${registering ? 'register' : 'login'}`, {
        method: 'POST', headers: { 'Content-Type': 'application/json' }, body
    });
});
accountLogout.addEventListener('click', () => {
    if (!accountBusy) void updateAccount('/api/account/logout', { method: 'POST' });
});
account.addEventListener('close', () => { accountForm.reset(); });
void updateAccount('/api/account');
